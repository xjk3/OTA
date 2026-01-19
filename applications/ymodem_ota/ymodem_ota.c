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
#include <ymodem.h>
#include <stdlib.h>
#include "rt_fota.h"

static enum rym_code on_begin(struct rym_ctx *ctx, rt_uint8_t *buf, rt_size_t len) {
    const struct fal_partition *dl = fal_partition_find("download");
    if (dl) fal_partition_erase_all(dl); // 接收前全擦，保证干净
    return RYM_CODE_ACK;
}
static enum rym_code on_data(struct rym_ctx *ctx, rt_uint8_t *buf, rt_size_t len) {
    const struct fal_partition *dl = fal_partition_find("download");
    static uint32_t off = 0;
    if (ctx->stage == RYM_STAGE_ESTABLISHING) off = 0;
    fal_partition_write(dl, off, buf, len);
    off += len;
    return RYM_CODE_ACK;
}
static enum rym_code on_end(struct rym_ctx *ctx, rt_uint8_t *buf, rt_size_t len) {
    return RYM_CODE_ACK;
}
void ym_up(void) {
    struct rym_ctx ctx;
    rt_kprintf("Ymodem Start...\n");
    if (rym_recv_on_device(&ctx, rt_console_get_device(), RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX,
                           on_begin, on_data, on_end, 1000) == RT_EOK) {
        rt_kprintf("\nDownload OK. Installing...\n");
        if (rt_fota_upgrade() == 0) rt_hw_cpu_reset();
    }
}
MSH_CMD_EXPORT(ym_up, Firmware Upgrade);
