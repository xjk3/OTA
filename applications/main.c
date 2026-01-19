/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-01-17     RT-Thread    first version
 */
#include <rtthread.h>
#include <rtdevice.h>
#include <fal.h>
#include "rt_fota.h"

/* ---------------- 可配置项 ---------------- */
#define BOOT_WAIT_TIME_MS      5000  /* 等待时间：5秒 */
#define STOP_BOOT_KEY_COUNT    5     /* 需要连续按回车的次数 */
/* --------------------------------------- */
/* 保存原始的接收回调函数指针 */
static rt_err_t (*orig_rx_indicate)(rt_device_t dev, rt_size_t size) = RT_NULL;

/* 定义一个空的接收回调函数，用于“屏蔽” Shell 的感知 */
static rt_err_t dummy_rx_indicate(rt_device_t dev, rt_size_t size)
{
    return RT_EOK;
}

int main(void)
{
    /* 1. 初始化 */
    fal_init();
    rt_thread_mdelay(100); /* 稍作延时确保系统稳定 */
    rt_fota_print_logo();

    /* 2. 自动升级检测逻辑 (优先处理) */
    const struct fal_partition *dl = fal_partition_find("download");
    uint8_t magic[3];
    if (dl && fal_partition_read(dl, 0, magic, 3) >= 0) {
        if (magic[0] == 'R' && magic[1] == 'B' && magic[2] == 'L') {
            rt_kprintf("[Boot] Found firmware. Upgrading...\n");
            if (rt_fota_upgrade() == 0) {
                rt_kprintf("[Boot] Success. Resetting...\n");
                rt_thread_mdelay(100);
                rt_hw_cpu_reset();
            }
        }
    }

    /* 3. 获取控制台设备 */
    rt_device_t dev = rt_console_get_device();
    rt_thread_t shell_tid = rt_thread_find("tshell");

    if (dev)
    {
        rt_kprintf("[Boot] Press 'Enter' %d times within %d sec to enter Shell...\n",
                   STOP_BOOT_KEY_COUNT, BOOT_WAIT_TIME_MS / 1000);

        /* ==================== 关键修改：劫持中断回调 ==================== */

        /* A. 挂起 Shell 线程，防止处理激活shell的回车输入被拦截 */
        if (shell_tid) rt_thread_suspend(shell_tid);

        /* B. 保存原有的回调（这是 FinSH 注册的） */
        orig_rx_indicate = dev->rx_indicate;

        /* C. 设置的空回调。串口收到数据不会提前唤醒 Shell  */
        rt_device_set_rx_indicate(dev, dummy_rx_indicate);

        /* ============================================================== */

        uint32_t start_tick = rt_tick_get();
        int enter_count = 0;
        char ch;

        while (rt_tick_get() - start_tick < rt_tick_from_millisecond(BOOT_WAIT_TIME_MS))
        {
            /* 轮询读取数据 */
            if (rt_device_read(dev, 0, &ch, 1) == 1)
            {
                if (ch == '\r' || ch == '\n')
                {
                    enter_count++;
                    rt_kprintf("*");
                }
                else
                {
                    enter_count = 0;
                }

                /* 触发进入 Shell */
                if (enter_count >= STOP_BOOT_KEY_COUNT)
                {
                    rt_kprintf("\n[Boot] Enter Shell Mode.\n");
                    rt_kprintf("[Boot] Use 'ym_up' to update.\n");

                    /* === 恢复现场 === */
                    /* 恢复 Shell 的回调 */
                    rt_device_set_rx_indicate(dev, orig_rx_indicate);
                    /* 唤醒 Shell 线程 */
                    if (shell_tid) rt_thread_resume(shell_tid);
                    rt_schedule();

                    return 0; /* 退出 main */
                }
            }
            rt_thread_mdelay(5);
        }

        /* === 超时未触发，恢复现场后跳转 === */
        /* 恢复回调，防止底层驱动异常 */
        rt_device_set_rx_indicate(dev, orig_rx_indicate);
        if (shell_tid) rt_thread_resume(shell_tid);
    }

    /* 4. 跳转 APP */
    rt_kprintf("\n[Boot] Timeout. Jumping...\n");
    rt_thread_mdelay(50);

    rt_fota_jump_to_app();

    /* 5. 跳转失败回到shell*/
    rt_kprintf("[Boot] Jump failed! Shell restored.\n");
    return 0;
}
