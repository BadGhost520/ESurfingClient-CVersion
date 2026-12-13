#include "utils/text/TextUtils.h"

#include "core/States.h"

#include "utils/platform/PlatformInternal.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

#include "utils/platform/PlatformInternal.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>

static const char b64_enc[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

char* bytes2base64(const uint8_t* in, const size_t len)
{
    if (in == NULL && len > 0) return NULL;

    const size_t olen = 4 * ((len + 2) / 3);
    char* out = malloc(olen + 1);
    if (!out) return NULL;

    size_t i = 0, j = 0;
    while (i < len)
    {
        const uint32_t a = in[i++];
        const uint32_t b = (i < len) ? in[i++] : 0;
        const uint32_t c = (i < len) ? in[i++] : 0;
        const uint32_t t = (a << 16) | (b << 8) | c;

        out[j++] = b64_enc[(t >> 18) & 0x3F];
        out[j++] = b64_enc[(t >> 12) & 0x3F];
        out[j++] = b64_enc[(t >> 6)  & 0x3F];
        out[j++] = b64_enc[t & 0x3F];
    }

    switch (len % 3)
    {
        case 1:
            out[olen - 2] = '=';
            out[olen - 1] = '=';
            break;
        case 2:
            out[olen - 1] = '=';
            break;
        default:
            break;
    }

    out[olen] = '\0';
    return out;
}

uint8_t* base642bytes(const char* in, size_t* out_len)
{
    if (in == NULL || out_len == NULL) return NULL;

    const size_t in_len = strlen(in);

    if (in_len == 0)
    {
        uint8_t* p = malloc(1);
        if (p) *out_len = 0;
        return p;
    }

    if (in_len % 4 != 0) return NULL;

    int dec[256];
    for (int i = 0; i < 256; ++i) dec[i] = -1;
    for (int i = 0; i < 64; ++i)
        dec[(unsigned char)b64_enc[i]] = i;

    const size_t max_out = in_len / 4 * 3;
    uint8_t* out = malloc(max_out ? max_out : 1);
    if (!out) return NULL;

    size_t j = 0;

    for (size_t i = 0; i < in_len; i += 4)
    {
        const int v0 = dec[(unsigned char)in[i]];
        const int v1 = dec[(unsigned char)in[i + 1]];
        const int v2 = (in[i + 2] == '=') ? -2 : dec[(unsigned char)in[i + 2]];
        const int v3 = (in[i + 3] == '=') ? -2 : dec[(unsigned char)in[i + 3]];

        /* 前两个字符必须是合法 Base64 字符，不能是 '=' */
        if (v0 < 0 || v1 < 0)
        {
            free(out);
            return NULL;
        }

        /* -1 表示非法字符 */
        if (v2 == -1 || v3 == -1)
        {
            free(out);
            return NULL;
        }

        /* 严格校验 '=' 填充 */
        if (v2 == -2)
        {
            /* 第三个是 '='，第四个也必须是 '=' */
            if (v3 != -2)
            {
                free(out);
                return NULL;
            }

            /* 填充只能出现在最后一个 4 字符块 */
            if (i + 4 != in_len)
            {
                free(out);
                return NULL;
            }
        }
        else if (v3 == -2)
        {
            /* 第四个是 '='，第三个必须是有效字符，且必须是最后一块 */
            if (i + 4 != in_len)
            {
                free(out);
                return NULL;
            }
        }

        const uint32_t t =
            ((uint32_t)v0 << 18) |
            ((uint32_t)v1 << 12) |
            ((v2 < 0 ? 0u : (uint32_t)v2) << 6) |
            (v3 < 0 ? 0u : (uint32_t)v3);

        out[j++] = (t >> 16) & 0xFF;
        if (v2 >= 0) out[j++] = (t >> 8) & 0xFF;
        if (v3 >= 0) out[j++] = t & 0xFF;
    }

    *out_len = j;
    return out;
}

bytes_t str2bytes(const char* str)
{
    bytes_t ba = {0};
    if (!str) return ba;
    ba.len = strlen(str);
    ba.data = (uint8_t*)malloc(ba.len);
    if (ba.data) memcpy(ba.data, str, ba.len);
    return ba;
}

uint64_t str2uint64(const char* str)
{
    if (!str) return 0;
    while (isspace((unsigned char)*str)) str++;
    if (*str == '\0' || *str == '-') return 0;
    char* end_ptr;
    errno = 0;
    const uint64_t value = strtoull(str, &end_ptr, 10);
    if (errno == ERANGE) return 0;
    if (end_ptr == str) return 0;
    while (isspace((unsigned char)*end_ptr)) end_ptr++;
    if (*end_ptr != '\0') return 0;
    return value;
}

char* uint642str(const uint64_t num)
{
    char* result = malloc(22);
    if (!result) return NULL;
    snprintf(result, 22, "%" PRIu64, num);
    return result;
}

bool get_rand_bytes(uint8_t* buf, const size_t len)
{
    if (!buf || !len) return false;
    memset(buf, 0, len);
#ifdef _WIN32
    if (len > UINT32_MAX) return false;
    HCRYPTPROV h_crypt_prov;
    if (!CryptAcquireContext(&h_crypt_prov, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) return false;
    const bool ok = CryptGenRandom(h_crypt_prov, (DWORD)len, buf) != 0;
    if (!ok) memset(buf, 0, len);
    CryptReleaseContext(h_crypt_prov, 0);
    return ok;
#else
    const int fd = open("/dev/urandom", O_RDONLY);
    if (fd == -1) return false;
    size_t offset = 0;
    while (offset < len)
    {
        const ssize_t n = read(fd, buf + offset, len - offset);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0)
        {
            memset(buf, 0, len);
            break;
        }
        offset += (size_t)n;
    }
    close(fd);
    return offset == len;
#endif
}
