/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-01-17     86152       the first version
 */
/* applications/tiny_aes.h */
#ifndef _TINY_AES_H_
#define _TINY_AES_H_

#include <stdint.h>
#include <string.h>

/* 模式定义 */
#ifndef AES_ENCRYPT
#define AES_ENCRYPT 1
#endif

#ifndef AES_DECRYPT
#define AES_DECRYPT 0
#endif

/* AES128 轮数配置 */
#define AES_BLOCKLEN   16
#define AES_KEYLEN     16
#define AES_keyExpSize 176

/* 上下文结构体 - 必须完整定义以分配栈内存 */
struct tiny_aes_ctx
{
    uint8_t RoundKey[AES_keyExpSize];
};

/* API 声明 */
void tiny_aes_setkey_dec(struct tiny_aes_ctx *ctx, const uint8_t *key, int keysize);
void tiny_aes_setkey_enc(struct tiny_aes_ctx *ctx, const uint8_t *key, int keysize);
void tiny_aes_crypt_ecb(struct tiny_aes_ctx *ctx, int mode, const uint8_t *input, uint8_t *output);

#endif /* _TINY_AES_H_ */
