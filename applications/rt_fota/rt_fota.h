/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-01-17     86152       the first version
 */
#ifndef __RT_FOTA_H__
#define __RT_FOTA_H__
#include <rtthread.h>

/* AES-128 密钥 (必须16字节) */
#define FOTA_AES_KEY  {0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x10}

struct fota_head {
    char magic[4];       // "RBL" (固定标志)
    uint32_t algo;       // 1: AES加密
    uint32_t raw_size;   // 原始 bin 大小
    uint32_t pkg_size;   // 加密后包大小
    char version[16];    // 版本号 (例如 "1.0.2")
    uint8_t padding[32]; // 保留填充 (64 - 16 - 16 = 32字节)
};

void rt_fota_print_logo(void);
int rt_fota_upgrade(void);
void rt_fota_jump_to_app(void);
#endif
