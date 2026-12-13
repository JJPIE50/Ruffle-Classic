/* SPDX-License-Identifier: GPL-3.0-only */
#include "decompress.h"
#include "../../vendor/zlib/puff.h"
#include "../../vendor/lzma/LzmaDec.h"
#include <string.h>

struct ruffle_lzma_allocator {
    ISzAlloc api;
    ruffle_alloc_fn alloc_fn;
    ruffle_free_fn free_fn;
};
static void *lz_alloc(ISzAllocPtr p, size_t n)
{
    struct ruffle_lzma_allocator *a = (struct ruffle_lzma_allocator *)(void *)p;
    return a->alloc_fn ? a->alloc_fn(n) : 0;
}
static void lz_free(ISzAllocPtr p, void *v)
{
    struct ruffle_lzma_allocator *a = (struct ruffle_lzma_allocator *)(void *)p;
    if (a->free_fn) a->free_fn(v);
}
static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint32_t adler32_bytes(const uint8_t *p, size_t n)
{
    uint32_t a = 1, b = 0;
    size_t i;
    for (i = 0; i < n; ++i) {
        a += p[i]; if (a >= 65521u) a -= 65521u;
        b += a; b %= 65521u;
    }
    return (b << 16) | a;
}
static int expand_cws(const uint8_t *src, size_t size, uint8_t *dst, size_t out_size)
{
    unsigned long out_len, in_len;
    uint16_t zheader;
    uint32_t expected_adler;
    int rc;
    if (size < 14 || out_size < 8) return RUFFLE_EXPAND_BAD_LENGTH;
    zheader = (uint16_t)(((uint16_t)src[8] << 8) | src[9]);
    if ((src[8] & 15u) != 8u || (zheader % 31u) != 0 || (src[9] & 32u))
        return RUFFLE_EXPAND_BAD_STREAM;
    out_len = (unsigned long)(out_size - 8u);
    in_len = (unsigned long)(size - 14u);
    rc = puff(dst + 8, &out_len, src + 10, &in_len);
    if (rc != 0 || out_len != out_size - 8u || in_len != size - 14u)
        return RUFFLE_EXPAND_BAD_STREAM;
    expected_adler = ((uint32_t)src[size-4] << 24) |
        ((uint32_t)src[size-3] << 16) | ((uint32_t)src[size-2] << 8) |
        (uint32_t)src[size-1];
    if (adler32_bytes(dst + 8, out_size - 8u) != expected_adler)
        return RUFFLE_EXPAND_BAD_CHECKSUM;
    return RUFFLE_EXPAND_OK;
}
static int expand_zws(const uint8_t *src, size_t size, uint8_t *dst,
                      size_t out_size, ruffle_alloc_fn alloc_fn,
                      ruffle_free_fn free_fn)
{
    struct ruffle_lzma_allocator allocator;
    SizeT out_len, in_len;
    ELzmaStatus status = LZMA_STATUS_NOT_SPECIFIED;
    uint32_t compressed_len, dict_size;
    int rc;
    if (size < 17) return RUFFLE_EXPAND_BAD_LENGTH;
    compressed_len = le32(src + 8);
    if ((size_t)compressed_len != size - 17u) return RUFFLE_EXPAND_BAD_LENGTH;
    dict_size = le32(src + 13);
    /* Protect the iPod heap from hostile multi-gigabyte dictionaries. */
    if (dict_size > 8u * 1024u * 1024u) return RUFFLE_EXPAND_UNSUPPORTED;
    allocator.api.Alloc = lz_alloc;
    allocator.api.Free = lz_free;
    allocator.alloc_fn = alloc_fn;
    allocator.free_fn = free_fn;
    out_len = (SizeT)(out_size - 8u);
    in_len = (SizeT)compressed_len;
    rc = LzmaDecode(dst + 8, &out_len, src + 17, &in_len, src + 12, 5,
                    LZMA_FINISH_END, &status, &allocator.api);
    if (rc != SZ_OK || out_len != out_size - 8u ||
        (status != LZMA_STATUS_FINISHED_WITH_MARK &&
         status != LZMA_STATUS_MAYBE_FINISHED_WITHOUT_MARK))
        return RUFFLE_EXPAND_BAD_STREAM;
    return RUFFLE_EXPAND_OK;
}
int ruffle_swf_expand(const uint8_t *src, size_t src_size, uint8_t *dst,
                      size_t dst_capacity, size_t *dst_size,
                      ruffle_alloc_fn alloc_fn, ruffle_free_fn free_fn)
{
    uint32_t declared;
    int rc;
    if (!src || !dst || !dst_size || src_size < 8)
        return RUFFLE_EXPAND_BAD_HEADER;
    if (src[1] != 'W' || src[2] != 'S' || src[3] == 0)
        return RUFFLE_EXPAND_BAD_HEADER;
    declared = le32(src + 4);
    if (declared < 8 || declared > dst_capacity)
        return RUFFLE_EXPAND_BAD_LENGTH;
    if (src[0] == 'F') {
        if (src_size != declared) return RUFFLE_EXPAND_BAD_LENGTH;
        memcpy(dst, src, declared);
    } else if (src[0] == 'C') {
        rc = expand_cws(src, src_size, dst, declared);
        if (rc) return rc;
        memcpy(dst, src, 8);
        dst[0] = 'F';
    } else if (src[0] == 'Z') {
        rc = expand_zws(src, src_size, dst, declared, alloc_fn, free_fn);
        if (rc) return rc;
        memcpy(dst, src, 8);
        dst[0] = 'F';
    } else return RUFFLE_EXPAND_BAD_HEADER;
    *dst_size = declared;
    return RUFFLE_EXPAND_OK;
}
