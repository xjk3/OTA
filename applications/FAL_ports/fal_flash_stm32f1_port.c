/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-01-17     86152       the first version
 */
#include <fal.h>
#include <rtthread.h>
#include <stm32f1xx_hal.h>

#define FLASH_ADDR_START 0x08000000
#define PAGE_SIZE        1024 // RBT6=1024, RCT6=2048

static int init(void) { return 0; }

static int read(long offset, uint8_t *buf, size_t size) {
    size_t i;
    uint32_t addr = FLASH_ADDR_START + offset;
    for (i = 0; i < size; i++, addr++, buf++) *buf = *(uint8_t *) addr;
    return size;
}

static int write(long offset, const uint8_t *buf, size_t size) {
    rt_err_t result = RT_EOK;
    uint32_t addr = FLASH_ADDR_START + offset;
    uint32_t end_addr = addr + size;
    if (addr % 4 != 0) return -1;

    HAL_FLASH_Unlock();
    while (addr < end_addr) {
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, *((uint32_t *)buf)) == HAL_OK) {
            if (*(uint32_t *)addr != *((uint32_t *)buf)) { result = -RT_ERROR; break; }
            addr += 4; buf += 4;
        } else { result = -RT_ERROR; break; }
    }
    HAL_FLASH_Lock();
    return (result == RT_EOK) ? size : -1;
}

static int erase(long offset, size_t size) {
    uint32_t addr = FLASH_ADDR_START + offset;
    FLASH_EraseInitTypeDef pEraseInit;
    uint32_t PageError = 0;

    HAL_FLASH_Unlock();
    pEraseInit.TypeErase = FLASH_TYPEERASE_PAGES;
    pEraseInit.Banks = FLASH_BANK_1;
    pEraseInit.PageAddress = addr;
    pEraseInit.NbPages = (size + PAGE_SIZE - 1) / PAGE_SIZE;

    if (HAL_FLASHEx_Erase(&pEraseInit, &PageError) != HAL_OK) {
        HAL_FLASH_Lock(); return -1;
    }
    HAL_FLASH_Lock();
    return size;
}

const struct fal_flash_dev stm32_onchip_flash = {
    .name = "stm32_onchip",
    .addr = FLASH_ADDR_START,
    .len = 128 * 1024, // 修改为你的芯片总大小
    .blk_size = PAGE_SIZE,
    .ops = {init, read, write, erase},
    .write_gran = 32
};
