#include "cipher/CipherUtils.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

char* bytes_2_hex(const uint8_t* bytes, const size_t len)
{
    if (!bytes || len == 0 || len > (SIZE_MAX - 1) / 2) return NULL;
    char* hex = s_malloc(len * 2 + 1);
    if (!hex) return NULL;
    for (size_t i = 0; i < len; i++) sprintf(hex + i * 2, "%02X", bytes[i]);
    hex[len * 2] = '\0';
    return hex;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

uint8_t* hex_2_bytes(const char* hex, size_t* out_len)
{
    if (!hex || !out_len) return NULL;
    const size_t hex_len = strlen(hex);
    if (hex_len % 2 != 0) return NULL;
    const size_t byte_len = hex_len / 2;
    uint8_t* bytes = s_malloc(byte_len);
    if (!bytes) return NULL;
    for (size_t i = 0; i < byte_len; i++)
    {
        const int high = hex_digit(hex[i * 2]);
        const int low = hex_digit(hex[i * 2 + 1]);
        if (high < 0 || low < 0)
        {
            s_free(bytes);
            return NULL;
        }
        bytes[i] = (uint8_t)((high << 4) | low);
    }
    *out_len = byte_len;
    return bytes;
}

void* s_malloc(const size_t size)
{
    if (size == 0) return NULL;
    void* ptr = malloc(size);
    if (!ptr)
    {
        fprintf(stderr, "内存分配失败: %zu bytes\n", size);
        exit(EXIT_FAILURE);
    }
    return ptr;
}

void* s_calloc(const size_t count, const size_t size)
{
    if (count == 0 || size == 0) return NULL;
    void* ptr = calloc(count, size);
    if (!ptr)
    {
        fprintf(stderr, "内存分配失败: %zu * %zu bytes\n", count, size);
        exit(EXIT_FAILURE);
    }
    return ptr;
}

void s_free(void* ptr)
{
    if (ptr) free(ptr);
}

size_t s_strlen(const char* str)
{
    return str ? strlen(str) : 0;
}

uint8_t* pkcs7_padding(const uint8_t* data, const size_t data_len, const size_t block_size, size_t* out_len)
{
    if (!data || !out_len || block_size == 0 || block_size > UINT8_MAX) return NULL;
    size_t padding = block_size - data_len % block_size;
    if (padding == 0) padding = block_size;
    if (data_len > SIZE_MAX - padding) return NULL;
    const size_t padded_len = data_len + padding;
    uint8_t* padded = s_malloc(padded_len);
    if (!padded) return NULL;
    memcpy(padded, data, data_len);
    memset(padded + data_len, (uint8_t)padding, padding);
    *out_len = padded_len;
    return padded;
}

uint8_t* rm_pkcs7_padding(const uint8_t* data, const size_t data_len, size_t* out_len)
{
    if (!data || !out_len || data_len == 0) return NULL;
    const uint8_t padding = data[data_len - 1];
    if (padding == 0 || padding > data_len) return NULL;
    for (size_t i = data_len - padding; i < data_len; i++) if (data[i] != padding) return NULL;
    const size_t unpadded_len = data_len - padding;
    uint8_t* unpadded = s_malloc(unpadded_len);
    memcpy(unpadded, data, unpadded_len);
    *out_len = unpadded_len;
    return unpadded;
}

uint8_t* pad_2_multiple(const uint8_t* data, const size_t data_len, const size_t multiple, size_t* out_len)
{
    if (!data || !out_len || multiple == 0) return NULL;
    const size_t padding = (multiple - data_len % multiple) % multiple;
    if (data_len > SIZE_MAX - padding) return NULL;
    const size_t padded_len = data_len + padding;
    uint8_t* padded = s_calloc(padded_len, 1);
    if (!padded) return NULL;
    memcpy(padded, data, data_len);
    *out_len = padded_len;
    return padded;
}

uint32_t uint32_bswap(const uint32_t value)
{
    return (value & 0x000000FFu) << 24 |
           (value & 0x0000FF00u) << 8 |
           (value & 0x00FF0000u) >> 8 |
           (value & 0xFF000000u) >> 24;
}

uint32_t bytes_2_uint32_be(const uint8_t* bytes)
{
    if (!bytes) return 0;
    return (uint32_t)bytes[0] << 24 |
           (uint32_t)bytes[1] << 16 |
           (uint32_t)bytes[2] << 8 |
           (uint32_t)bytes[3];
}

uint32_t bytes_2_uint32_le(const uint8_t* bytes)
{
    if (!bytes) return 0;
    return (uint32_t)bytes[3] << 24 |
           (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[1] << 8 |
           (uint32_t)bytes[0];
}

void uint32_2_bytes_be(const uint32_t value, uint8_t* bytes)
{
    if (!bytes) return;
    bytes[0] = (uint8_t)(value >> 24);
    bytes[1] = (uint8_t)(value >> 16);
    bytes[2] = (uint8_t)(value >> 8);
    bytes[3] = (uint8_t)value;
}

void uint32_2_bytes_le(const uint32_t value, uint8_t* bytes)
{
    if (!bytes) return;
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

void xor_bytes(const uint8_t* a, const uint8_t* b, uint8_t* result, const size_t len)
{
    if (!a || !b || !result) return;
    for (size_t i = 0; i < len; i++) result[i] = a[i] ^ b[i];
}