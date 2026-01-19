/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-01-17     86152       the first version
 */
#include <rtthread.h>
#include <fal.h>
#include <string.h>
#include <stdlib.h>
#include "rt_fota.h"
#include "tiny_aes.h" // 引用 tinycrypt
/* ---------------- 日志宏定义 ---------------- */
#define LOG_I(...) do { rt_kprintf("[FOTA] "); rt_kprintf(__VA_ARGS__); rt_kprintf("\n"); } while(0)
#define LOG_E(...) do { rt_kprintf("[FOTA_ERR] "); rt_kprintf(__VA_ARGS__); rt_kprintf("\n"); } while(0)

/* ---------------- 配置参数 ---------------- */
#define BUF_SZ   512 //缓存区大小

/* AES 密钥 */
static const uint8_t aes_key[16] = FOTA_AES_KEY;

/* Logo */
void rt_fota_print_logo(void) {
    rt_kprintf("\n");
    rt_kprintf("  ______   _____   _____ \n");
    rt_kprintf(" |  __  | |_   _| |  _  |\n");
    rt_kprintf(" | |  | |   | |   | |_| |\n");
    rt_kprintf(" | |__| |   | |   |  _  |\n");
    rt_kprintf(" |______|   |_|   |_| |_|\n");
    rt_kprintf("RT-FOTA (AES128 Enabled)\n");
}

/* 跳转 */
/* 跳转到 APP */
void rt_fota_jump_to_app(void)
{
    typedef void (*pFunction)(void);
    pFunction Jump_To_Application;
    uint32_t JumpAddress;
    uint32_t app_addr = 0;

    /* 1. 通过 FAL 查找 "app" 分区 */
    const struct fal_partition *part = fal_partition_find("app");

    if (part == RT_NULL) {
        LOG_E("Partition 'app' not found!");
        return;
    }

    /* 2. 修正点：通过分区内的设备名，查找 Flash 设备对象 */
    /* FAL 分区结构体里存的是 flash_name (字符串)，不是指针 */
    const struct fal_flash_dev *flash_dev = fal_flash_device_find(part->flash_name);

    if (flash_dev == RT_NULL) {
        LOG_E("Flash device '%s' not found!", part->flash_name);
        return;
    }

    /* 3. 计算 APP 绝对物理地址
     * app_addr = Flash设备基地址 + 分区偏移量
     */
    app_addr = flash_dev->addr + part->offset;

    LOG_I("APP Partition found at: 0x%08X", app_addr);

    /* 4. 检查栈顶地址是否合法 (SRAM 范围检查) */
    if (((*(__IO uint32_t*)app_addr) & 0x2FFE0000 ) == 0x20000000)
    {
        LOG_I("Valid Stack Pointer. Jumping...");
        rt_thread_mdelay(100);
        rt_hw_interrupt_disable();

        SCB->VTOR = app_addr;

        JumpAddress = *(__IO uint32_t*) (app_addr + 4);
        Jump_To_Application = (pFunction) JumpAddress;

        __set_MSP(*(__IO uint32_t*) app_addr);

        Jump_To_Application();
    }
    else
    {
        LOG_E("No valid APP found at 0x%08X", app_addr);
        /* 打印出该地址的数据，帮助排查是否是全FF */
        LOG_E("Data at addr: 0x%08X", *(__IO uint32_t*)app_addr);
    }
}

/* AES 解密块 */
static void decrypt_block(uint8_t *buf, uint32_t len) {
    struct tiny_aes_ctx ctx;

    /* 1. 初始化解密密钥 */
    tiny_aes_setkey_dec(&ctx, aes_key, 128);

    /* 2. 分组解密 (ECB模式，每16字节一组) */
    /* 注意：AES_DECRYPT 宏在 tiny_aes.h 中定义为 0 */
    for(uint32_t i = 0; i < len; i += 16) {
        tiny_aes_crypt_ecb(&ctx, AES_DECRYPT, buf + i, buf + i);
    }
}

/* 升级主逻辑 */
int rt_fota_upgrade(void) {
    const struct fal_partition *dl = fal_partition_find("download");
    const struct fal_partition *app = fal_partition_find("app");
    struct fota_head head;
    uint8_t *buf = RT_NULL;
    int status = -1; // 默认失败

    size_t total_write = 0, limit = 0, offset = 0;
    int is_encrypted = 0;

    if (!dl || !app) { LOG_E("Part missing"); return -1; }

    buf = rt_malloc(BUF_SZ);
    if (!buf) { LOG_E("OOM"); return -1; }

    do {
        /* 1. 读取头部 */
        if (fal_partition_read(dl, 0, (uint8_t*)&head, sizeof(head)) < 0) {
            LOG_E("Read Header Failed");
            break;
        }

        /* 2. 校验 Magic */
        if (strncmp(head.magic, "RBL", 3) == 0) {

            /* --- 版本号校验打印实现 --- */
            head.version[15] = '\0';

            LOG_I("-----------------------------");
            LOG_I("Firmware Header Validated.");
            LOG_I("Version: %s", head.version);  // <--- 打印版本号
            LOG_I("Size:    %d bytes", head.raw_size);
            LOG_I("-----------------------------");

            if (head.algo == 1) is_encrypted = 1;
            limit = head.pkg_size;
            offset = sizeof(head); // 数据从头部之后开始

        } else {
            /* 如果没有 RBL 头，视为原始 bin 文件 */
            LOG_I("Raw BIN detected (No Version Info)");
            limit = dl->len;
            offset = 0;
        }

        /* 3. 擦除 APP 分区 */
        LOG_I("Erasing APP...\n");
        if (fal_partition_erase_all(app) < 0) {
            LOG_E("Erase failed"); break;
        }

        /* 4. 循环搬运与解密 */
        int loop_err = 0;
        while (total_write < limit) {
            size_t len = (limit - total_write) > BUF_SZ ? BUF_SZ : (limit - total_write);

            if (fal_partition_read(dl, offset + total_write, buf, len) < 0) {
                loop_err = 1; break;
            }

            if (is_encrypted) {
                decrypt_block(buf, (len + 15) & ~0x0F);
            }

            if (fal_partition_write(app, total_write, buf, len) < 0) {
                loop_err = 1; break;
            }
            total_write += len;
            rt_kprintf(".");
        }
        if (loop_err) {
            LOG_E("Upgrade loop error");
            break;
        }

        status = 0; // 成功

    } while (0);

    /* 清理工作 */
    if (status == 0) {
        LOG_I("\nDone!");
        uint8_t zero[64] = {0};
        fal_partition_write(dl, 0, zero, 64); // 清除头部
    } else {
        LOG_E("\nFailed! Clearing download partition...");
        uint8_t clean[64];
        memset(clean, 0xFF, 64);
        fal_partition_write(dl, 0, clean, 64); // 破坏头部防止死循环
    }

    if (buf) rt_free(buf);
    return status;
}

