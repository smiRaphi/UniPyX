#include "util.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned long DWORD;
XIMPORT(xcompress, kernel32)
XEXPORT long __stdcall XMemCreateDecompressionContext(int CodecType, const void *pCodecParams, DWORD Flags, void **pContext);
XEXPORT void __stdcall XMemDestroyDecompressionContext(void *pContext);
XEXPORT long __stdcall XMemDecompress(void *pContext, void *pDestination, size_t *pDestSize, const void *pSource, size_t SrcSize);
XEXPORT long __stdcall XMemDecompressSegmentTD(void *pContext, void *pDestination, size_t *pDestSize, const void *pSource,
                                              size_t SrcSize, size_t DestSize, size_t Offset);

struct OZUserData {
    const u8 *ib;
    size_t ip;
    size_t is;
    u8 *ob;
    size_t op;
    size_t os;
};
static size_t oz_readb(void *ctx, u8 *buf, size_t s) {
    struct OZUserData *u = *(struct OZUserData **)ctx;
    if (u->ip + s > u->is) s = u->is - u->ip;
    memcpy(buf, u->ib + u->ip, s);
    u->ip += s;
    return s;
}
static size_t oz_writeb(void *ctx, const u8 *buf, size_t s) {
    struct OZUserData *u = *(struct OZUserData **)ctx;
    if (u->op + s > u->os) s = u->os - u->op;
    memcpy(u->ob + u->op, buf, s);
    u->op += s;
    return s;
}
XIMPORT(unimplode6a)
#include <unimplode6a.h>
EXPORT int decompress_zip_implode(const u8 *restrict src, const size_t zsize,
                                        u8 *restrict dst, const size_t usize, const u16 flags) {
    ui6a_ctx *ui6a = NULL;
    struct OZUserData u;
    u.ib = src;u.ip = 0;u.is = zsize;
    u.ob = dst;u.op = 0;u.os = usize;

    ui6a = ui6a_create(&u);
    if (!ui6a) return -1;

    ui6a->cmpr_size = zsize;
    ui6a->uncmpr_size = usize;
    ui6a->bit_flags = flags;
    ui6a->cb_read = oz_readb;
    ui6a->cb_write = oz_writeb;

    ui6a_unimplode(ui6a);
    int r = ui6a->error_code;
    free(ui6a);
    return r;
}
XIMPORT(ozunreduce)
#include <ozunreduce.h>
EXPORT int decompress_zip_reduce(const u8 *restrict src, const size_t zsize,
                                       u8 *restrict dst, const size_t usize, const u8 level) {
    ozur_ctx *ozur = NULL;
    struct OZUserData u;
    u.ib = src;u.ip = 0;u.is = zsize;
    u.ob = dst;u.op = 0;u.os = usize;

    ozur = (ozur_ctx *)calloc(1, sizeof(ozur_ctx));
    if (!ozur) return -1;

    ozur->userdata = &u;
    ozur->cmpr_size = zsize;
    ozur->uncmpr_size = usize;
    ozur->cmpr_factor = level;
    ozur->cb_read = oz_readb;
    ozur->cb_write = oz_writeb;

    ozur_run(ozur);
    int r = ozur->error_code;
    free(ozur);
    return r;
}
XIMPORT(ozunshrink)
#include <ozunshrink.h>
EXPORT int decompress_zip_shrink(const u8 *restrict src, const size_t zsize,
                                       u8 *restrict dst, const size_t usize) {
    ozus_ctx *ozus = NULL;
    struct OZUserData u;
    u.ib = src;u.ip = 0;u.is = zsize;
    u.ob = dst;u.op = 0;u.os = usize;

    ozus = (ozus_ctx *)calloc(1, sizeof(ozus_ctx));
    if (!ozus) return -1;

    ozus->userdata = &u;
    ozus->cmpr_size = zsize;
    ozus->uncmpr_size = usize;
    ozus->cb_read = oz_readb;
    ozus->cb_write = oz_writeb;

    ozus_run(ozus);
    int r = ozus->error_code;
    free(ozus);
    return r;
}

XIMPORT(lzfse)
EXPORT ssize_t decompress_lzfse(const u8 *restrict src, const size_t zsize,
                                      u8 *restrict dst, const size_t usize) {
    void *aux = malloc(lzfse_decode_scratch_size());
    if (!aux) return -1;
    ssize_t r = lzfse_decode_buffer(dst, usize, src, zsize, aux);
    free(aux);
    return r;
}

XIMPORT(lpaq8_zzz)
#include <lpaq8_zzz.h>
EXPORT ssize_t decompress_lpaq8(u8 *restrict src, size_t zsize,
                                u8 *restrict dst, const size_t usize) {
    size_t us = usize;
    u8 d1;
    size_t d2;
    int r = lpaq8D(src, zsize, dst, &us, &d1, &d2);
    if (r != 0) return -r;
    return us;
}

typedef struct {
    void *buf;
    size_t size;
    size_t pos;
} ZSTD_Buffer;
XIMPORT(zstd)
void *ZSTD_createDCtx(void);
EXPORT ssize_t decompress_zstd(u8 *restrict src, const  size_t zsize,
                              u8 **restrict dst, const ssize_t usize,
                         const u8 *restrict dct, const  size_t dsize) {
    void *ctx = ZSTD_createDCtx();
    if (!ctx) return -1;
    ssize_t r;
    if (usize != -1)
        r = ZSTD_decompress_usingDict(ctx, *dst, usize, src, zsize, dct, dsize);
    else {
        r = ZSTD_initDStream_usingDict(ctx, dct, dsize);
        if (r < 0) goto cleanup;
        size_t us = ZSTD_DStreamOutSize();
        if (*dst == NULL) {
            *dst = malloc(us);
            if (!*dst) { r = -1; goto cleanup; }
        }

        ZSTD_Buffer ibuf = { src, zsize, 0 };
        ZSTD_Buffer obuf = { *dst, us, 0 };

        while (1) {
            r = ZSTD_decompressStream(ctx, &obuf, &ibuf);
            if (r < 0) goto cleanup;
            if (r == 0) {
                r = obuf.pos;
                break;
            }

            if (obuf.size == obuf.pos) {
                us *= 2;
                u8 *ndst = realloc(*dst, us);
                if (!ndst) { r = -1; goto cleanup; }
                *dst = ndst;
                obuf.buf = *dst;
                obuf.size = us;
            } else if (ibuf.size == ibuf.pos) {
                r = -1;
                goto cleanup;
            }
        }
    }

cleanup:
    ZSTD_freeDCtx(ctx);
    return r;
}

XIMPORT(Aaru.Compression.Native.WinZipJpeg)
EXPORT ssize_t decompress_winzip_jpeg(const u8 *restrict src, const size_t zsize,
                                            u8 *restrict dst, ssize_t usize) {
    s32 r = AARU_zip_winzipjpeg_decode_buffer(src, zsize, dst, &usize);
    if (r < 0) return r;
    return usize;
}

XIMPORT(tersedecompress)
EXPORT ssize_t decompress_terse(const u8 *restrict src, const size_t zsize,
                                      u8 *restrict dst, const ssize_t usize, const s8 text) {
    return tersedecompress_decompress(src, zsize, dst, usize, text);
}

XIMPORT(libucl)
XEXPORT s32 ucl_nrv2b_decompress_8(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2b_decompress_le16(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2b_decompress_le32(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2b_decompress_safe_8(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2b_decompress_safe_le16(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2b_decompress_safe_le32(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2d_decompress_8(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2d_decompress_le16(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2d_decompress_le32(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2d_decompress_safe_8(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2d_decompress_safe_le16(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2d_decompress_safe_le32(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2e_decompress_8(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2e_decompress_le16(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2e_decompress_le32(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2e_decompress_safe_8(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2e_decompress_safe_le16(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);
XEXPORT s32 ucl_nrv2e_decompress_safe_le32(const u8 *src, u32 src_len, u8 *dst, u32 *dst_len, void *wrkmem);

XIMPORT(cmpsc16)
#include <cmpsc16.h>
static s32 cmpsc_read(void *ctx) {
    struct OZUserData *u = (struct OZUserData *)ctx;
    if (u->ip >= u->is) return -1;
    return u->ib[u->ip++];
}
static s32 cmpsc_write(void *ctx, const u8 *buf, size_t size) {
    struct OZUserData *u = (struct OZUserData *)ctx;
    if (u->op + size > u->os) return 1;
    memcpy(u->ob + u->op,buf,size);
    u->op += size;
    return 0;
}
EXPORT ssize_t decompress_cmpsc(const u8 *restrict src, size_t zsize,
                                      u8 *restrict dst, ssize_t usize) {
    struct OZUserData u;
    u.ib = src;u.ip = 0;u.is = zsize;
    u.ob = dst;u.op = 0;u.os = usize;
    const ssize_t r = cmpsc16_stream_decode(cmpsc_read, cmpsc_write, &u, usize >> 32, usize & MASK(32));
    if (r < 0) return r;
    return u.op;
}

XIMPORT(komihash)
#include <komihash.h>
EXPORT u64 hash_komihash(const u8 *buf, size_t size, const u64 seed) { return komihash(buf, size, seed); }

XIMPORT(polymur_hash)
#include <polymur-hash.h>
EXPORT u64 hash_polymur_seed(const u8 *buf, size_t size, u64 seed, u64 tweak) {
    PolymurHashParams p;
    polymur_init_params_from_seed(&p, seed);
    return polymur_hash(buf, size, &p, tweak);
}
EXPORT u64 hash_polymur_seeds(const u8 *buf, size_t size, u64 key, u64 seed, u64 tweak) {
    PolymurHashParams p;
    polymur_init_params(&p, key, seed);
    return polymur_hash(buf, size, &p, tweak);
}

EXPORT void free_exp(void *ptr) { free(ptr); }

#ifdef __cplusplus
}
#endif
