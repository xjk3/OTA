/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-01-17     86152       the first version
 */
#ifndef _FAL_CFG_H_
#define _FAL_CFG_H_

#include <rtconfig.h>
#include <board.h>

extern const struct fal_flash_dev stm32_onchip_flash;

#define FAL_FLASH_DEV_TABLE  { &stm32_onchip_flash, }

#define FAL_PART_TABLE                                                               \
{                                                                                    \
    {FAL_PART_MAGIC_WORD, "bootloader", "stm32_onchip", 0,            40*1024, 0}, \
    {FAL_PART_MAGIC_WORD, "app",        "stm32_onchip", 40*1024,      44*1024, 0}, \
    {FAL_PART_MAGIC_WORD, "download",   "stm32_onchip", (40+44)*1024, 44*1024, 0}, \
}
#endif /* _FAL_CFG_H_ */
