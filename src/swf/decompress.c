/* SPDX-License-Identifier: GPL-3.0-only */
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_MALLOC
#include "decompress.h"
#include "../../vendor/miniz/miniz_tinfl.h"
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
static int expand_cws(const uint8_t *src, size_t size, uint8_t *dst,
                      size_t out_size, ruffle_alloc_fn alloc_fn,
                      ruffle_free_fn free_fn)
{
    tinfl_decompressor *decoder;
    tinfl_status status;
    size_t in_len, out_len;
    if (size < 14 || out_size < 8 || !alloc_fn || !free_fn)
        return RUFFLE_EXPAND_BAD_LENGTH;
    decoder = (tinfl_decompressor *)alloc_fn(sizeof(*decoder));
    if (!decoder) return RUFFLE_EXPAND_NO_MEMORY;
    tinfl_init(decoder);
    in_len = size - 8u;
    out_len = out_size - 8u;
    status = tinfl_decompress(decoder, src + 8, &in_len, dst + 8, dst + 8,
                              &out_len, TINFL_FLAG_PARSE_ZLIB_HEADER |
                              TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF |
                              TINFL_FLAG_COMPUTE_ADLER32);
    free_fn(decoder);
    if (status != TINFL_STATUS_DONE || in_len != size - 8u ||
        out_len != out_size - 8u)
        return status == TINFL_STATUS_ADLER32_MISMATCH ?
               RUFFLE_EXPAND_BAD_CHECKSUM : RUFFLE_EXPAND_BAD_STREAM;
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
    /* Keep malicious streams from requesting huge LZMA history buffers. */
    if (dict_size > 2u * 1024u * 1024u) return RUFFLE_EXPAND_UNSUPPORTED;
    if (!alloc_fn || !free_fn) return RUFFLE_EXPAND_NO_MEMORY;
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
        rc = expand_cws(src, src_size, dst, declared, alloc_fn, free_fn);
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
