#include "util.h"
#include "const.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    u32 d[4];
} hash128_t;
typedef struct {
    u32 d[5];
} hash160_t;
typedef struct {
    u32 d[8];
} hash256_t;
typedef struct {
    u32 d[12];
} hash384_t;
typedef struct {
    u32 d[16];
} hash512_t;
#define HASH128_ABC(H) u32 a = (H).d[0], b = (H).d[1], c = (H).d[2], d = (H).d[3]
#define PHASH128_ABC(H) u32 a = (H)->d[0], b = (H)->d[1], c = (H)->d[2], d = (H)->d[3]
#define HASH160_ABC(H) u32 a = (H).d[0], b = (H).d[1], c = (H).d[2], d = (H).d[3], e = (H).d[4]
#define PHASH160_ABC(H) u32 a = (H)->d[0], b = (H)->d[1], c = (H)->d[2], d = (H)->d[3], e = (H)->d[4]
#define HASH256_ABC(H) u32 a = (H).d[0], b = (H).d[1], c = (H).d[2], d = (H).d[3], e = (H).d[4], f = (H).d[5], g = (H).d[6], h = (H).d[7]
#define PHASH256_ABC(H) u32 a = (H)->d[0], b = (H)->d[1], c = (H)->d[2], d = (H)->d[3], e = (H)->d[4], f = (H)->d[5], g = (H)->d[6], h = (H)->d[7]

// expects a zero padded buffer
static inline void md_pad64(u8 buf[0x40], u8 c, void *restrict H, const u64 bits,
                            void (*process_block)(void *restrict, const u32[16])) {
    u32 tbuf[0x10];
    buf[c] = 0x80;INCWi(c, 6);
    if (c > 0x38) c = 0;
    if (c == 0) {
        memcpy(tbuf, buf, 0x40);
        process_block(H, tbuf);
    }

    for (int i=c;i < 0x38;i++) buf[i] = 0;
    memcpy(tbuf, buf, 0x40);
    memcpy(tbuf + 14, &bits, 8);
    process_block(H, tbuf);
}
static inline void aes_mix(u32 *restrict arr,
                     const u32 i0, const u32 i1, const u32 i2, const u32 i3) {
    for (int i=0;i < 4;i++) {
        u32 a = arr[i0 * 4 + i];u32 b = arr[i1 * 4 + i];
        u32 c = arr[i2 * 4 + i];u32 d = arr[i3 * 4 + i];
        u32 ab = a ^ b;u32 bc = b ^ c;u32 cd = c ^ d;
        u32 abx = ((ab & 0x80808080U) >> 7) * 27
                     ^ ((ab & 0x7F7F7F7FU) << 1);
        u32 bcx = ((bc & 0x80808080U) >> 7) * 27
                     ^ ((bc & 0x7F7F7F7FU) << 1);
        u32 cdx = ((cd & 0x80808080U) >> 7) * 27
                     ^ ((cd & 0x7F7F7F7FU) << 1);
        arr[i0 * 4 + i] = abx ^ bc ^ d;
        arr[i1 * 4 + i] = bcx ^ cd ^ a;
        arr[i2 * 4 + i] = cdx ^ ab ^ d;
        arr[i3 * 4 + i] = abx ^ bcx ^ cdx ^ ab ^ c;
    }
}
static inline void aes_tbox(const u32 x0, const u32 x1, const u32 x2, const u32 x3,
                            u32 *restrict y0, u32 *restrict y1, u32 *restrict y2, u32 *restrict y3) {
    *y0 = AES0[x0 & 0xFF] ^ AES1[(x1 >> 8) & 0xFF] ^ AES2[(x2 >> 16) & 0xFF] ^ AES3[x3 >> 24];
    *y1 = AES0[x1 & 0xFF] ^ AES1[(x2 >> 8) & 0xFF] ^ AES2[(x3 >> 16) & 0xFF] ^ AES3[x0 >> 24];
    *y2 = AES0[x2 & 0xFF] ^ AES1[(x3 >> 8) & 0xFF] ^ AES2[(x0 >> 16) & 0xFF] ^ AES3[x1 >> 24];
    *y3 = AES0[x3 & 0xFF] ^ AES1[(x0 >> 8) & 0xFF] ^ AES2[(x1 >> 16) & 0xFF] ^ AES3[x2 >> 24];
}

static inline void shiftlx_arr32(u32 *restrict arr, const u32 o, const u32 s, const u32 c) {
    if (c < 2) return;
    u32 t = arr[o];
    for (u32 i=0;i < c - 1;i++) arr[o + i*s] = arr[o + (i + 1)*s];
    arr[o + (c - 1)*s] = t;
}
static inline void shiftrx_arr32(u32 *restrict arr, const u32 o, const u32 s, const u32 c) {
    if (c < 2) return;
    u32 t = arr[o + (c - 1)*s];
    for (u32 i=c - 1;i > 0;i--) arr[o + i*s] = arr[o + (i - 1)*s];
    arr[o] = t;
}
static inline void swap_arr32(u32 *restrict arr, const u32 i1, const u32 i2) {
    u32 t = arr[i1];
    arr[i1] = arr[i2];
    arr[i2] = t;
}
static inline void arr_swap(u8 *restrict arr, u8 *restrict Tarr, const size_t size, const size_t len) {
    memcpy(Tarr, arr + (size - len), len);
    memmove(arr + len, arr, size - len);
    memcpy(arr, Tarr, len);
}
static inline void arr32_swap(u32 *restrict arr, u32 *restrict Tarr, const size_t size, const size_t len) {
    arr_swap((u8 *)arr, (u8 *)Tarr, size * sizeof(u32), len * sizeof(u32));
}
static inline void swaple32_arr(u32 *restrict arr, const size_t size) {
    for (size_t i=0;i < size;i++) arr[i] = SWAPLE32(arr[i]);
}
static inline void swapbe32_arr(u32 *restrict arr, const size_t size) {
    for (size_t i=0;i < size;i++) arr[i] = SWAPBE32(arr[i]);
}
static inline void arr32_map8(u32 *restrict arr, u32 *restrict out, const u8 size, const u8 *restrict map) {
    for (u8 i=0;i < size;i++) out[i] = arr[map[i]];
}
static inline void arr32_map8i(u32 *restrict arr, u32 *restrict out, const u8 size, const u8 *restrict map) {
    for (u8 i=0;i < size;i++) out[i] = arr[size - 1 - map[i]];
}

typedef struct {
    s32 MATRIX_A;
    u32 TEMPERING_MASK_B;
    u32 TEMPERING_MASK_C;
    u32 INIT_MULT;

    s32 mt[MT_N];
    s32 mti;
} MT19937S;
#define INIT_MT19937S(X) MT19937S X = { .MATRIX_A = (s32)MT_MATRIX_A, .TEMPERING_MASK_B = MT_TEMPERING_MASK_B,\
                                        .TEMPERING_MASK_C = MT_TEMPERING_MASK_C, .INIT_MULT = MT_INIT_MULT,\
                                        .mt = { 0 }, .mti = MT_N + 1 }
void MT19937S_seed(MT19937S *restrict ctx, s32 seed) {
    ctx->mt[0] = seed;
    for (ctx->mti=1;ctx->mti < MT_N;ctx->mti++) {
        s32 last = ctx->mt[ctx->mti - 1];
        ctx->mt[ctx->mti] = (s32)(ctx->INIT_MULT * (u32)(last ^ (last >> 30)) + (u32)ctx->mti);
    }
}
s32 MT19937S_rand(MT19937S *restrict ctx) {
    s32 y;
    const s32 mag01[2] = { 0x0U, ctx->MATRIX_A };

    if (ctx->mti >= MT_N) {
        int i = 0;

        for (;i < MT_N - MT_M;i++) {
            y = (ctx->mt[i] & MT_MSK_U) | (ctx->mt[i + 1] & MT_MSK_L);
            ctx->mt[i] = ctx->mt[i + MT_M] ^ (y >> 1) ^ mag01[y & 1];
        }
        for (;i < MT_N - 1;i++) {
            y = (ctx->mt[i] & MT_MSK_U) | (ctx->mt[i + 1] & MT_MSK_L);
            ctx->mt[i] = ctx->mt[i + (MT_M - MT_N)] ^ (y >> 1) ^ mag01[y & 1];
        }
        y = (ctx->mt[MT_N - 1] & MT_MSK_U) | (ctx->mt[0] & MT_MSK_L);
        ctx->mt[MT_N - 1] = ctx->mt[MT_M - 1] ^ (y >> 1) ^ mag01[y & 1];
        ctx->mti = 0;
    }

    y = ctx->mt[ctx->mti++];
    y ^= y >> 11;
    y ^= (s32)(((u32)y << 7) & ctx->TEMPERING_MASK_B);
    y ^= (s32)(((u32)y << 15) & ctx->TEMPERING_MASK_C);
    y ^= y >> 18;
    return y;
}

typedef struct {
    u32 MATRIX_A;
    u32 TEMPERING_MASK_B;
    u32 TEMPERING_MASK_C;
    u32 INIT_MULT;

    u32 mt[MT_N];
    u32 mti;
} MT19937U;
#define INIT_MT19937U(X) MT19937U X = { .MATRIX_A = MT_MATRIX_A, .TEMPERING_MASK_B = MT_TEMPERING_MASK_B,\
                                        .TEMPERING_MASK_C = MT_TEMPERING_MASK_C, .INIT_MULT = MT_INIT_MULT,\
                                        .mt = { 0 }, .mti = MT_N + 1 }
void MT19937U_seed(MT19937U *restrict ctx, u32 seed) {
    ctx->mt[0] = seed;
    for (ctx->mti=1;ctx->mti < MT_N;ctx->mti++) {
        u32 last = ctx->mt[ctx->mti - 1];
        ctx->mt[ctx->mti] = (u32)(ctx->INIT_MULT * (u32)(last ^ (last >> 30)) + (u32)ctx->mti);
    }
}
u32 MT19937U_rand(MT19937U *restrict ctx) {
    u32 y;
    const u32 mag01[2] = { 0x0U, ctx->MATRIX_A };

    if (ctx->mti >= MT_N) {
        int i = 0;

        for (;i < MT_N - MT_M;i++) {
            y = (ctx->mt[i] & MT_MSK_U) | (ctx->mt[i + 1] & MT_MSK_L);
            ctx->mt[i] = ctx->mt[i + MT_M] ^ (y >> 1) ^ mag01[y & 1];
        }
        for (;i < MT_N - 1;i++) {
            y = (ctx->mt[i] & MT_MSK_U) | (ctx->mt[i + 1] & MT_MSK_L);
            ctx->mt[i] = ctx->mt[i + (MT_M - MT_N)] ^ (y >> 1) ^ mag01[y & 1];
        }
        y = (ctx->mt[MT_N - 1] & MT_MSK_U) | (ctx->mt[0] & MT_MSK_L);
        ctx->mt[MT_N - 1] = ctx->mt[MT_M - 1] ^ (y >> 1) ^ mag01[y & 1];
        ctx->mti = 0;
    }

    y = ctx->mt[ctx->mti++];
    y ^= y >> 11;
    y ^= (u32)(((u32)y << 7) & ctx->TEMPERING_MASK_B);
    y ^= (u32)(((u32)y << 15) & ctx->TEMPERING_MASK_C);
    y ^= y >> 18;
    return y;
}

u16 micro_c_rand(u16 state) {
    return state * MICRO_C_RAND_A + MICRO_C_RAND_C;
}

EXPORT void decrypt_inv(u8 *restrict buf, const size_t size) {
    for (size_t p=0;p < size;p++) buf[p] = ~buf[p];
}
EXPORT void decrypt_swp4(u8 *restrict buf, const size_t size) {
    for (size_t p=0;p < size;p++) buf[p] = SWAP8(buf[p]);
}
EXPORT void decrypt_swp16(u16 *restrict buf, const size_t size) {
    for (size_t p=0;p < size / 2;p++) buf[p] = SWAP16(buf[p]);
}
EXPORT void decrypt_swp32(u32 *restrict buf, const size_t size) {
    for (size_t p=0;p < size / 4;p++) buf[p] = SWAP32(buf[p]);
}
EXPORT void decrypt_swp64(u64 *restrict buf, const size_t size) {
    for (size_t p=0;p < size / 8;p++) buf[p] = SWAP64(buf[p]);
}
EXPORT void decrypt_roll(u8 *restrict buf, const size_t size,
                   const u8 *restrict key, const size_t ksize) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] -= key[kc++];
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_rolr(u8 *restrict buf, const size_t size,
                   const u8 *restrict key, const size_t ksize) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] += key[kc++];
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_croll(u8 *restrict buf, const size_t size,
                    const u8 *restrict key, const size_t ksize) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] -= (key[kc++] + p);
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_crolr(u8 *restrict buf, const size_t size,
                    const u8 *restrict key, const size_t ksize) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] += (key[kc++] + p);
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_xor(u8 *restrict buf, const size_t size,
                  const u8 *restrict key, const size_t ksize) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] ^= key[kc++];
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_rxor(u8 *restrict buf, const size_t size, const u8 key) {
    if (size == 0) return;
    buf[0] ^= key;
    for (size_t p=1;p < size;p++) buf[p] ^= buf[p - 1];
}
EXPORT void decrypt_cxor(u8 *restrict buf, const size_t size,
                   const u8 *restrict key, const size_t ksize, const size_t iv) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] ^= (key[kc++] + p + iv);
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_cxori(u8 *restrict buf, const size_t size,
                    const u8 *restrict key, const size_t ksize, const size_t iv) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] ^= (size - (p + iv)) ^ key[kc++];
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_cxors(u8 *restrict buf, const size_t size,
                    const u8 *restrict key, const size_t ksize, const size_t iv) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] = (buf[p] - (p + iv)) ^ key[kc++];
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_cxorm(u8 *restrict buf, const size_t size,
                    const u8 *restrict key, const size_t ksize, const size_t iv) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] ^= (p + iv) * key[kc++];
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_dxor(u8 *restrict buf,  const size_t size,
                   const u8 *restrict key1, const size_t ksize1,
                   const u8 *restrict key2, const size_t ksize2) {
    size_t kc1 = 0;
    size_t kc2 = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] ^= key1[kc1++] ^ key2[kc2++];
        if (kc1 >= ksize1) kc1 = 0;
        if (kc2 >= ksize2) kc2 = 0;
    }
}
EXPORT void decrypt_rlcg(u8 *restrict buf, const size_t size, const u8 key, const u8 iv) {
    u8 tmp = iv;
    for (size_t p=0;p < size;p++) {
        u8 tmp2 = buf[p];
        buf[p] ^= tmp + key;
        tmp = tmp2;
    }
}
EXPORT void decrypt_tea(const u8 *restrict src, const size_t size, u8 *restrict dst,
                              u8 *restrict key, const s8 le) {
    u32 *k = (u32 *)key;
    const u32 *inp = (u32 *)src;
    u32 *out = (u32 *)dst;
    size_t bc = size / 4;

    #define TEA_SWAP32(x) (le) ? SWAPLE32((x)) : SWAPBE32((x))
    for (int i=0;i < 4;i++) k[i] = TEA_SWAP32(k[i]);

    for (size_t p=0;p < bc;p+=2) {
        u32 v0 = TEA_SWAP32(inp[p]);
        u32 v1 = TEA_SWAP32(inp[p + 1]);

        u32 sv = (GOLDEN_RATIO32 * 32) & 0xFFFFFFFF;
        for (int i = 0; i < 32; i++) {
            v1 -= ((v0 << 4) + k[2]) ^ (v0 + sv) ^ ((v0 >> 5) + k[3]);
            v0 -= ((v1 << 4) + k[0]) ^ (v1 + sv) ^ ((v1 >> 5) + k[1]);
            sv -= GOLDEN_RATIO32;
        }

        out[p] = TEA_SWAP32(v0);
        out[p + 1] = TEA_SWAP32(v1);
    }
}
EXPORT void decrypt_rsdk3(u8 *restrict buf, const size_t size,
                    const u8 *restrict key1, const u8 *restrict key2) {
    u8 kn = (size >> 2) & 0x7F;
    u8 k2p = (kn % 9) + 1;
    u8 k1p = (kn % k2p) + 1;
    s8 swp = 0;

    for (size_t p=0;p < size;p++) {
        u8 b = buf[p];
        b ^= key2[k2p++] ^ kn;
        if (swp) b = SWAP8(b);
        b ^= key1[k1p++];
        buf[p] = b;

        if (k1p <= 19 || k2p <= 11) {
            if (k1p > 19) {
                k1p = 1;
                swp = !swp;
            }
            if (k2p > 11) {
                k2p = 1;
                swp = !swp;
            }
        } else {
            kn = (kn + 1) & 0x7F;
            if (swp) {
                k1p = (kn % 12) + 6;
                k2p = (kn % 5) + 4;
            } else {
                k1p = (kn % 15) + 3;
                k2p = (kn % 7) + 1;
            }
            swp = !swp;
        }
    }
}
EXPORT void decrypt_rsdk4(u8 *restrict buf, const size_t size,
                    const u32 key1, const u32 key2,
                    const u8 *restrict keyx1, const u8 *restrict keyx2) {
    s8 swp = 0;
    u8 k1p = 0;
    u8 k2p = 8;
    u8 kn = (size >> 2) & 0x7F;

    for (size_t p=0;p < size;p++) {
        u8 b = buf[p];
        b ^= keyx2[k2p++] ^ kn;
        if (swp) b = SWAP8(b);
        b ^= keyx1[k1p++];
        buf[p] = b;

        if (k1p <= 15) {
            if (k2p > 12) {
                k2p = 0;
                swp = !swp;
            }
        } else if (k2p <= 8) {
            k1p = 0;
            swp = !swp;
        } else {
            kn = (kn + 2) & 0x7F;
            u32 t1 = HIMUL64(key2, kn);
            t1 += (kn - t1) >> 1;
            u32 t2 = (HIMUL64(key1, kn) >> 3) * 3;
            if (swp) {
                k1p = kn - (t1 >> 2) * 7;
                k2p = kn - (t2 << 2) + 2;
            } else {
                k1p = kn - (t2 << 2) + 3;
                k2p = kn - (t1 >> 2) * 7;
            }
            swp = !swp;
        }
    }
}
EXPORT void decrypt_rsdk5(u8 *restrict buf, const size_t size,
                    const u8 *restrict key1, const u8 *restrict key2) {
    s8 swp = 0;
    u8 k1p = 0;
    u8 k2p = 8;
    u8 kn = (size >> 2) & 0x7F;

    for (size_t p=0;p < size;p++) {
        u8 b = buf[p];
        b ^= key2[k2p++] ^ kn;
        if (swp) b = SWAP8(b);
        b ^= key1[k1p++];
        buf[p] = b;

        if (k1p <= 15) {
            if (k2p > 12) {
                k2p = 0;
                swp = !swp;
            }
        } else if (k2p <= 8) {
            k1p = 0;
            swp = !swp;
        } else {
            kn = (kn + 2) & 0x7F;
            if (swp) {
                k1p = kn % 7;
                k2p = (kn % 12) + 2;
            } else {
                k1p = (kn % 12) + 3;
                k2p = kn % 7;
            }
            swp = !swp;
        }
    }
}
EXPORT void decrypt_hornby(u8 *restrict buf, const size_t size,
                     const u8 key, const u8 msk) {
    if (size < 2) return;

    buf[1] ^= key;
    for (size_t i=1;i < size;i++) buf[i] ^= buf[i - 1] ^ (buf[i] & msk);
}
EXPORT void init_selene(u8 *restrict dst, const u8 *restrict key, const size_t ksize, const u32 seed) {
    INIT_MT19937S(mt);
    MT19937S_seed(&mt,seed);
    size_t kc = 0;

    for (size_t i=0;i < 0x10000;i++) {
        dst[i] = (u8)(key[kc++] ^ (MT19937S_rand(&mt) >> 16));
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_playpond_rc4(u8 *restrict buf, const size_t size, const u8 *restrict key, const size_t ksize, const size_t drop) {
    u8 S[0x100];
    for (u16 i=0;i < 0x100;i++) S[i] = i;

    u8 j = 0;
    size_t kp = 0;
    for (size_t ix=0;ix < 0x100;ix++) {
        for (size_t i=0;i < 0x100;i++) {
            j += S[i] + key[kp++];
            if (kp >= ksize) kp = 0;
            u8 b = S[j];
            S[j] = S[i];
            S[i] = b;
        }
    }

    j = 0;
    u8 i = 0;
    for (size_t ix=0;ix < drop;ix++) {
        j += S[++i];
        u8 b = S[j];
        S[j] = S[i];
        S[i] = b;
    }

    for (size_t p=0;p < size;p++) {
        j += S[++i];
        u8 b = S[j];
        S[j] = S[i];
        S[i] = b;
        buf[p] ^= S[(S[i] + S[j]) & 0xFF];
    }
}
EXPORT void decrypt_zipcrypto(u8 *restrict buf, const size_t size, const u8 *restrict key, const size_t ksize) {
    u32 crc32t[0x100];
    for (size_t i=0;i < 0x100;i++) {
        u32 c = i;
        for (size_t j=0;j < 8;j++) {
            if (c & 1) c = (c >> 1) ^ 0xEDB88320;
            else c = c >> 1;
        }
        crc32t[i] = c;
    }
    #define crc32(crc,b) ((crc) >> 8) ^ crc32t[((crc) ^ (b)) & 0xFF]

    u32 k0 = 0x12345678;
    u32 k1 = 0x23456789;
    u32 k2 = 0x34567890;

    #define mix(b) \
        k0 = crc32(k0,(b));\
        k1 += (k0 & 0xFF);\
        k1 = k1 * 0x8088405 + 1;\
        k2 = crc32(k2,k1 >> 24);

    for (size_t p=0;p < ksize;p++) {
        mix(key[p]);
    }

    for (size_t p=0;p < size;p++) {
        u32 k = k2 | 2;
        buf[p] ^= (k * (k^1)) >> 8;
        mix(buf[p]);
    }

    #undef crc32
    #undef mix
}
EXPORT void decrypt_remedy_ras(u8 *restrict buf, const size_t size, const u32 key) {
    s32 tmp1 = key;
    if (!tmp1) tmp1 = 1;
    u8 tmp2 = 0x12;

    for (size_t p=0;p < size;p++) {
        tmp1 = -2 * (tmp1 / 177) + 171 * (tmp1 % 177);
        u8 b = ((buf[p] << p % 5) | (buf[p] >> (8 - p % 5))) ^ tmp2;
        tmp2 += 6;
        buf[p] = (u8)(b + tmp1);
    }
}
EXPORT void init_empire_magic(u8 *restrict buf) {
    u64 seed = 0x8647d59f;
    u32 state = 0;
    for (u16 i=0;i < 0x400;i++) {
        u64 prod = seed * 0x4e35;
        state = (((u32)prod == 0xFFFFFFFF) | ((u32)seed * 0x15a)) + (u32)(prod >> 32) + state * 0x4e35;
        buf[i] = (u8)state;
        seed = (u32)prod + 1;
    }
}
EXPORT void decrypt_empire_magic(u8 *restrict buf, const size_t size, const u8 *restrict key, const size_t ksize,
                           const u8 *restrict table, const u32 offset) {
    for (size_t p=0;p < size;p++)
        buf[p] = (buf[p] + 1 + key[p % ksize]) ^ table[(offset + p) % 0x3cb];
}
EXPORT void decrypt_camelot_xor(u8 *restrict buf, const size_t size, const u8 key) {
    if (size < 2) return;
    u8 tkey = key * 4;
    u8 pre = buf[size - 1];
    for (ssize_t p=size - 2;p >= 0;p--) {
        u8 tpre = buf[p];
        buf[p] ^= ROT8R(pre, 1) ^ tkey;
        pre = tpre;
        tkey += key;
    }
}
EXPORT void decrypt_camelot_rand(u8 *restrict buf, const size_t size, const u8 key, const u32 seed, const size_t drop) {
    if (size < 2) return;
    INIT_MT19937U(mt);
    mt.TEMPERING_MASK_C = MT_CAMELOT_TEMPERING_MASK_C;
    MT19937U_seed(&mt,seed);
    for (size_t i=0;i < drop;i++) MT19937U_rand(&mt);

    u8 tkey = key * 4;
    u8 pre = buf[size - 1];
    for (ssize_t p=size - 2;p >= 0;p--) {
        u8 tpre = buf[p];
        buf[p] ^= ROT8R(pre, 1) ^ tkey ^ (u8)MT19937U_rand(&mt);
        pre = tpre;
        tkey += key;
    }
}
EXPORT s8 decrypt_zipd(u8 *restrict buf, const size_t size) {
    if (size < 7) return -1;
    const u8 chk[6] = ZIPD_CHECK;

    u16 s=0;
    while (1) {
        u16 ts = s;
        ts = micro_c_rand(ts);
        s8 match = 1;
        for (u8 p=0;p < 6;p++) {
            if ((u8)(buf[1 + p] ^ (ts = micro_c_rand(ts))) != chk[p]) {
                match = 0;
                break;
            }
        }
        if (match) break;
        if (s == 0xFFFF) return -1;
        s++;
    }

    for (size_t p=0;p < size;p++) buf[p] ^= (s = micro_c_rand(s));
    return 0;
}
EXPORT void decrypt_legaia2(u32 *restrict buf, const size_t size, const u32 key) {
    u32 k = key * ((buf[1] & 0xFFFF) ^ (buf[1] >> 16));
    for (size_t p=4;p < size / 4;p++) {
        buf[p] ^= k;
        k = k * 5 + 1;
    }
}
EXPORT void decrypt_ady_glue(u8 *restrict buf, const size_t size,
                       const u8 *restrict key, const size_t ksize) {
    size_t kc = 0;
    for (size_t p=0;p < size;p++) {
        buf[p] = ROT8R(buf[p] - key[kc++], 1);
        if (kc >= ksize) kc = 0;
    }
}
EXPORT void decrypt_airrc4(u8 *restrict buf, const size_t size, const u8 *restrict key, const size_t ksize) {
    u8 S[0x100];
    for (u16 i=0;i < 0x100;i++) S[i] = i;
    u8 j = 0;
    size_t kp = 0;
    for (u16 i=0;i < 0x100;i++) {
        j += S[i] + key[kp++];
        if (kp >= ksize) kp = 0;
        S[i] ^= S[j];
        S[j] ^= S[i];
        S[i] ^= S[j];
    }

    u8 i = 0;
    j = 0;
    for (size_t p=0;p < size;p++) {
        j += S[++i];
        S[i] ^= S[j];
        S[j] ^= S[i];
        S[i] ^= S[j];
        buf[p] ^= S[(S[i] + S[j]) & 0xFF];
    }
}
EXPORT void decrypt_eac(u8 *restrict buf, const size_t size, const u8 key) {
    if (size < 2) return;

    buf[size - 1] += key - key * size;
    for (size_t p=size - 2;p > 0;p--)
        buf[p] += -key * p - buf[p + 1];
    buf[0] -= buf[1];
}
EXPORT void decrypt_blackenergy_rc4(u8 *restrict buf, const size_t size, const u8 *restrict key, const size_t ksize) {
    u8 S[0x100];
    size_t kp = 0;
    for (u16 i=0;i < 0x100;i++) {
        S[i] = i ^ key[kp++];
        if (kp >= ksize) kp = 0;
    }
    u8 i = 0;
    u8 j = 0;
    for (size_t p=0;p < size;p++) {
        j += S[++i];
        u8 ix = S[i] + S[j];
        u8 b = S[i];
        S[i] = S[j];
        S[j] = b;
        buf[p] ^= S[ix];
    }
}
EXPORT void decrypt_mua(u32 *restrict buf, const size_t size, const u16 key,
                  const u16 kadd, const u8 kshf, const u32 kxor,
                  const u32 mul, const u32 add) {
    u32 k = (key + kadd) & 0xFFFF;
    if (k & 0x8000) k |= 0xFFFF0000;
    k = (((k << kshf) | k) ^ kxor) & 0xFFFFFFF;
    for (size_t p=0;p < size / 4;p++) {
        k = (k * mul + add) & 0xFFFFFFF;
        buf[p] ^= k;
    }
}

static inline u32 tfit_get_t(const u32 *t, const u8 *buf, const u8 x) {
    return t[0x100 * x + buf[x]];
}
#define TFIT_ROUND_BLOCK(t,n,x10, x11, x12, x13,\
                             x20, x21, x22, x23,\
                             x30, x31, x32, x33,\
                             x40, x41, x42, x43)\
    void CONCATX(t,crypt_tfit_round##n)(u8 *restrict buf, const u32 *restrict k, const u32 *restrict t) {\
        u32 tmp[4];\
        tmp[0] = tfit_get_t(t,buf,x10) ^ tfit_get_t(t,buf,x11) ^ tfit_get_t(t,buf,x12) ^ tfit_get_t(t,buf,x13) ^ k[0];\
        tmp[1] = tfit_get_t(t,buf,x20) ^ tfit_get_t(t,buf,x21) ^ tfit_get_t(t,buf,x22) ^ tfit_get_t(t,buf,x23) ^ k[1];\
        tmp[2] = tfit_get_t(t,buf,x30) ^ tfit_get_t(t,buf,x31) ^ tfit_get_t(t,buf,x32) ^ tfit_get_t(t,buf,x33) ^ k[2];\
        tmp[3] = tfit_get_t(t,buf,x40) ^ tfit_get_t(t,buf,x41) ^ tfit_get_t(t,buf,x42) ^ tfit_get_t(t,buf,x43) ^ k[3];\
        memcpy(buf,tmp,0x10);\
    }
TFIT_ROUND_BLOCK(en,A, 0 ,1 ,2 ,3 ,
                       4 ,5 ,6 ,7 ,
                       8 ,9 ,10,11,
                       12,13,14,15)
TFIT_ROUND_BLOCK(en,B, 0 ,5 ,10,15,
                       3 ,4 ,9 ,14,
                       2 ,7 ,8 ,13,
                       1 ,6 ,11,12)
TFIT_ROUND_BLOCK(de,B, 0 ,7 ,10,13,
                       1, 4 ,11,14,
                       2, 5 ,8 ,15,
                       3, 6 ,9 ,12)
static inline void decrypt_tfit_block(const u8 *restrict src, u8 *dst, const u8 *iv,
                                      const size_t rounds, const u32 *restrict k, const u32 *restrict t) {
    u8 tmp[16];
    if (iv != NULL) {
        for (size_t i=0;i < 16;i++) tmp[i] = src[i] ^ iv[i];
    } else memcpy(tmp,src,0x10);
    encrypt_tfit_roundA(tmp,k + 0,t + 0x0000);
    encrypt_tfit_roundA(tmp,k + 4,t + 0x1000);
    for (size_t i=2;i < rounds - 1;i++)
        decrypt_tfit_roundB(tmp,k + i*4,t + i*0x1000);
    encrypt_tfit_roundA(tmp,k + (rounds - 1)*4,t + (rounds - 1)*0x1000);
    memcpy(dst,tmp,0x10);
}
static inline void encrypt_tfit_block(const u8 *restrict src, u8 *dst, const u8 *iv,
                                      const size_t rounds, const u32 *restrict k, const u32 *restrict t) {
    u8 tmp[16];
    if (iv != NULL) {
        for (size_t i=0;i < 16;i++) tmp[i] = src[i] ^ iv[i];
    } else memcpy(tmp,src,0x10);
    encrypt_tfit_roundA(tmp,k + 0,t + 0x0000);
    encrypt_tfit_roundA(tmp,k + 4,t + 0x1000);
    for (size_t i=2;i < rounds - 1;i++)
        encrypt_tfit_roundB(tmp,k + i*4,t + i*0x1000);
    encrypt_tfit_roundA(tmp,k + (rounds - 1)*4,t + (rounds - 1)*0x1000);
    memcpy(dst,tmp,0x10);
}
EXPORT void decrypt_tfit(u8 *restrict src, const size_t size, u8 *restrict dst, const u8 *restrict iv,
                   const u32 *restrict key, const u32 *restrict table, const size_t block_size) {
    u8 tmp[16];
    memcpy(tmp,iv,0x10);
    for (size_t p=0;p < size;p += block_size + 0x10) {
        for (size_t i=0;i < block_size / 16;i++) {
            decrypt_tfit_block(src + p + i*16, dst + p + i*16, tmp, 17, key, table);
            memcpy(tmp,dst + p + i*16,0x10);
        }
        decrypt_tfit_block(src + p + block_size, tmp, tmp, 17, key, table);
    }
}
EXPORT void mac_cmac_tfit(u8 *restrict src, const size_t size, u8 *restrict dst,
                    const u32 *restrict key, const u32 *restrict table) {
    u8 tmp[16] = {0};
    u8 lblk_scrmbl[16];

    encrypt_tfit_block(tmp, lblk_scrmbl, NULL, 13, key, table);
    DBLGF(lblk_scrmbl, lblk_scrmbl);
    if (size != 0) {
        size_t blocks = size / 16 + (size % 16 != 0);
        for (size_t i=0;i < blocks - 1;i++)
            encrypt_tfit_block(src + i*16, tmp, tmp, 13, key, table);
    }

    if (size % 16 || size == 0) {
        DBLGF(lblk_scrmbl, lblk_scrmbl);

        u8 block[16] = {0};
        block[size % 16] = 0x80;
        memcpy(block, src + size - (size % 16), size % 16);
        for (size_t i=0;i < 16;i++) tmp[i] ^= lblk_scrmbl[i] ^ block[i];
    } else {
        for (size_t i=0;i < 16;i++) tmp[i] ^= lblk_scrmbl[i] ^ src[size - 16 + i];
    }

    encrypt_tfit_block(tmp, dst, NULL, 13, key, table);
}

static inline u32 snow_amul(const u32 v) {
    return (v << 8) ^ SOSEMANUK_MUL[v >> 24];
}
static inline u32 snow_adiv(const u32 v) {
    return (v >> 8) ^ SOSEMANUK_DIV[v & 0xFF];
}
static inline u32 snow2_clock(u32 *restrict S, u32 *restrict R0, u32 *restrict R1, const u8 c) {
    S[c & 0xF] = snow_amul(S[c & 0xF]) ^ S[(c + 2) & 0xF] ^ snow_adiv(S[(c + 11) & 0xF]);
    u32 tmp = *R1 + S[(c + 5) & 0xF];
    *R1 = AES0[(*R0 >> 0) & 0xFF] ^ AES1[(*R0 >> 8) & 0xFF] ^ AES2[(*R0 >> 16) & 0xFF] ^ AES3[(*R0 >> 24) & 0xFF];
    *R0 = tmp;
    return (*R0 + S[c & 0xF]) ^ *R1 ^ S[(c + 1) & 0xFF];
}
EXPORT void decrypt_snow2(u8 *restrict buf, const size_t size, const u32 *restrict iv, const u32 *restrict key, const u8 ksize) {
    u32 R0 = 0,R1 = 0;
    u32 S[16];

    if (ksize == 16) {
        for (s8 i=0;i < 4;i++) S[15 - i] = SWAPBE32(key[i]);
        for (s8 i=0;i < 4;i++) S[11 - i] = ~S[15 - i];
        memcpy(S, S + 8, 8 * sizeof(u32));
    } else if (ksize == 32) {
        for (s8 i=0;i < 8;i++) S[15 - i] = SWAPBE32(key[i]);
        for (s8 i=0;i < 8;i++) S[7 - i] = ~S[15 - i];
    }
    S[15] ^= iv[3];
    S[12] ^= iv[2];
    S[10] ^= iv[1];
    S[9] ^= iv[0];

    for (s8 c=0;c < 32;c++) {
        u32 tmp = (R0 + S[(c + 15) & 0xF]) ^ R1;
        S[c & 0xF] = snow_amul(S[c & 0xF]) ^ S[(c + 2) & 0xF] ^ snow_adiv(S[(c + 11) & 0xF]) ^ tmp;
        tmp = R1 + S[(c + 5) & 0xF];
        R1 = AES0[(R0 >> 0) & 0xFF] ^ AES1[(R0 >> 8) & 0xFF] ^ AES2[(R0 >> 16) & 0xFF] ^ AES3[(R0 >> 24) & 0xFF];
        R0 = tmp;
    }

    for (size_t p = 0;p < size;p+=4) {
        const u32 k = snow2_clock(S,&R0,&R1,p >> 2);
        for (s8 i=0;i < ((p + 4 <= size) ? 4 : (size - p));i++) buf[p + i] ^= k >> (i * 8);
    }
}
static inline u32 snow2_nexon_clock(u32 *restrict S, u32 *restrict R0, u32 *restrict R1, const u8 c) {
    S[(15 - c) & 0xF] = snow_amul(S[(15 - c) & 0xF]) ^ S[(13 - c) & 0xF] ^ snow_adiv(S[(4 - c) & 0xF]);
    u32 tmp = *R1 + S[(10 - c) & 0xF];
    *R1 = AES0[(*R0 >> 0) & 0xFF] ^ AES1[(*R0 >> 8) & 0xFF] ^ AES2[(*R0 >> 16) & 0xFF] ^ AES3[(*R0 >> 24) & 0xFF];
    *R0 = tmp;
    return (*R0 + S[(15 - c) & 0xF]) ^ *R1 ^ S[(14 - c) & 0xF];
}
EXPORT void decrypt_snow2_nexon(u32 *restrict buf, const size_t size, const u32 *restrict iv, const u32 *restrict key, const u8 ksize) {
    u32 R0 = 0,R1 = 0;
    u32 S[16];

    if (ksize == 16) {
        for (s8 i=0;i < 4;i++) S[i] = SIGNEXT32(SWAPBE32(key[i]));
        for (s8 i=0;i < 4;i++) S[4 + i] = ~S[i];
        memcpy(S + 8, S, 8 * sizeof(u32));
    } else if (ksize == 32) {
        for (s8 i=0;i < 8;i++) S[i] = SIGNEXT32(SWAPBE32(key[i]));
        for (s8 i=0;i < 8;i++) S[8 + i] = ~S[i];
    }
    S[0] ^= iv[0]; // unconfirmed
    S[3] ^= iv[1];
    S[5] ^= iv[2];
    S[6] ^= iv[3];

    for (s8 c=0;c < 32;c++) {
        u32 tmp = (R0 + S[(0 - c) & 0xF]) ^ R1;
        S[(15 - c) & 0xF] = snow_amul(S[(15 - c) & 0xF]) ^ S[(13 - c) & 0xF] ^ snow_adiv(S[(4 - c) & 0xF]) ^ tmp;
        tmp = R1 + S[(10 - c) & 0xF];
        R1 = AES0[(R0 >> 0) & 0xFF] ^ AES1[(R0 >> 8) & 0xFF] ^ AES2[(R0 >> 16) & 0xFF] ^ AES3[(R0 >> 24) & 0xFF];
        R0 = tmp;
    }

    for (size_t p = 0;p < size >> 2;p++)
        buf[p] = SWAPLE32(SWAPLE32(buf[p]) - snow2_nexon_clock(S,&R0,&R1,p));
}

s8 twofish_initialized = 0;
u8 twofish_Q0[0x100];
u8 twofish_Q1[0x100];
u32 twofish_MDS[0x400];
static inline void twofish_genQ(const u8 *restrict t,u8 *restrict q) {
    u8 ae,be,ao,bo;
    for (s16 i=0;i < 0x100;i++) {
        ae = i >> 4;be = i & 0xF;
        ao = ae ^ be;bo = ae ^ ROT4R(be,1) ^ ((ae << 3) & 8);
        ae = t[0x00 + ao];be = t[0x10 + bo];
        ao = ae ^ be;bo = ae ^ ROT4R(be,1) ^ ((ae << 3) & 8);
        q[i] = t[0x20 + ao] | (t[0x30 + bo] << 4);
    }
}
#define HXX(o,q1,q2,i,K) twofish_MDS[(o) * 0x100 + (CONCAT(twofish_Q,q1)[CONCAT(twofish_Q,q2)[i] ^ K[8 + (o)]] ^ K[o])]
#define HXX3(o,q1,q2,q3,i,K) HXX(o,q2,q3,CONCAT(twofish_Q,q1)[i] ^ K[o + 16],K)
#define HXX4(o,q1,q2,q3,q4,i,K) HXX3(o,q2,q3,q4,CONCAT(twofish_Q,q1)[i] ^ K[o + 24],K)
static inline u32 twofish_h(const u32 i, const u8 *restrict K, const u8 kcycles) {
    switch (kcycles) {
        case 2: return HXX(0,0,0,i,K) ^ HXX(1,0,1,i,K) ^ HXX(2,1,0,i,K) ^ HXX(3,1,1,i,K);
        case 3: return HXX3(0,1,0,0,i,K) ^ HXX3(1,1,0,1,i,K) ^ HXX3(2,0,1,0,i,K) ^ HXX3(3,0,1,1,i,K);
        case 4: return HXX4(0,1,1,0,0,i,K) ^ HXX4(1,0,1,0,1,i,K) ^ HXX4(2,0,0,1,0,i,K) ^ HXX4(3,1,0,1,1,i,K);
    }
    return 0;
}
static inline void twofish_init(const u8 *restrict key, const size_t ksize, u32 *restrict K, u32 *restrict S) {
    if (!twofish_initialized) {
        twofish_genQ(TWOFISH_T0,twofish_Q0);
        twofish_genQ(TWOFISH_T1,twofish_Q1);

        u32 q,qe,q5;
        for (s16 i=0;i < 0x100;i++) {
            q = twofish_Q0[i];
            qe = (q  >> 1) ^ ((q  & 1) ? 0xB4 : 0);
            q5 = (qe >> 1) ^ ((qe & 1) ? 0xB4 : 0) ^ q;
            qe ^= q5;

            twofish_MDS[0x100 + i] = (q  << 24) | (q5 << 16) | (qe << 8) | qe;
            twofish_MDS[0x300 + i] = (q5 << 24) | (qe << 16) | (q  << 8) | q5;

            q = twofish_Q1[i];
            qe = (q  >> 1) ^ ((q  & 1) ? 0xB4 : 0);
            q5 = (qe >> 1) ^ ((qe & 1) ? 0xB4 : 0) ^ q;
            qe ^= q5;

            twofish_MDS[0x000 + i] = (qe << 24) | (qe << 16) | (q5 << 8) | q;
            twofish_MDS[0x200 + i] = (qe << 24) | (q  << 16) | (qe << 8) | q5;
        }

        twofish_initialized = 1;
    }

    u8 k[0x44] = {0};
    memcpy(k,key,ksize);
    u8 kcyc = (ksize + 7) / 8;
    if (kcyc < 2) kcyc = 2;

    for (s8 i=0;i < 40;i+=2) {
        u32 A = twofish_h(i,k,kcyc);
        u32 B = ROT32L(twofish_h(i + 1,k + 4,kcyc),8);
        A += B;
        B += A;
        K[i + 0] = A;
        K[i + 1] = ROT32L(B,9);
    }

    u8 *Kp = k + 8 * kcyc;
    u8 *Sp = k + 32;
    while (Kp > k) {
        Kp -= 8;
        memset(Sp,0,4);
        memcpy(Sp + 4,Kp,8);

        u8 *t = Sp + 11;
        while (t > Sp + 3) {
            u8 b = *t;
            t[-4] ^= b;
            u8 bx = (b << 1) ^ ((b & 0x80) ? 0x14D : 0);
            t[-2] ^= bx;
            bx ^= (b >> 1) ^ ((b & 1) ? 0xA6 : 0);
            t[-1] ^= bx;t[-3] ^= bx;
            t--;
        }
        Sp += 8;
    }

    u8 *kp = k + 32;
    switch (kcyc) {
        case 2: {
            for (s16 i=0;i < 0x100;i++) {
                S[0x000 + i] = HXX(0,0,0,i,kp);
                S[0x100 + i] = HXX(1,0,1,i,kp);
                S[0x200 + i] = HXX(2,1,0,i,kp);
                S[0x300 + i] = HXX(3,1,1,i,kp);
            }
            break;
        }
        case 3: {
            for (s16 i=0;i < 0x100;i++) {
                S[0x000 + i] = HXX3(0,1,0,0,i,kp);
                S[0x100 + i] = HXX3(1,1,0,1,i,kp);
                S[0x200 + i] = HXX3(2,0,1,0,i,kp);
                S[0x300 + i] = HXX3(3,0,1,1,i,kp);
            }
            break;
        }
        case 4: {
            for (s16 i=0;i < 0x100;i++) {
                S[0x000 + i] = HXX4(0,1,1,0,0,i,kp);
                S[0x100 + i] = HXX4(1,0,1,0,1,i,kp);
                S[0x200 + i] = HXX4(2,0,0,1,0,i,kp);
                S[0x300 + i] = HXX4(3,1,0,1,1,i,kp);
            }
            break;
        }
    }
}
#define twofish_round(A,B,C,D,T0,T1,S,K,r)\
    T0 = S[0x000 + ((A >> 0 ) & 0xFF)] ^ S[0x100 + ((A >> 8 ) & 0xFF)] ^ S[0x200 + ((A >> 16) & 0xFF)] ^ S[0x300 + ((A >> 24) & 0xFF)];\
    T1 = S[0x000 + ((B >> 24) & 0xFF)] ^ S[0x100 + ((B >> 0 ) & 0xFF)] ^ S[0x200 + ((B >> 8 ) & 0xFF)] ^ S[0x300 + ((B >> 16) & 0xFF)];\
    C = ROT32L(C,1) ^ (T0 +   T1 + K[8 + 2*(r)]);\
    D = ROT32R(D    ^ (T0 + 2*T1 + K[8 + 2*(r) + 1]),1);
static inline void decrypt_twofish_block(u8 *restrict buf, const u32 *restrict K, const u32 *restrict S) {
    u32 A = read32le(buf + 0 ) ^ K[4];
    u32 B = read32le(buf + 4 ) ^ K[5];
    u32 C = read32le(buf + 8 ) ^ K[6];
    u32 D = read32le(buf + 12) ^ K[7];

    u32 T0,T1;
    for (s8 i=16;i > 0;i-=2) {
        twofish_round(A,B,C,D,T0,T1,S,K,i - 1)
        twofish_round(C,D,A,B,T0,T1,S,K,i - 2)
    }

    u32 *bp = (u32 *)buf;
    bp[0] = SWAPLE32(C ^ K[0]);
    bp[1] = SWAPLE32(D ^ K[1]);
    bp[2] = SWAPLE32(A ^ K[2]);
    bp[3] = SWAPLE32(B ^ K[3]);
}
EXPORT void decrypt_twofish_ecb(u8 *restrict buf, const size_t size, const u8 *restrict key, const size_t ksize) {
    u32 S[0x400];
    u32 K[40];
    twofish_init(key, ksize, K, S);
    for (size_t i=0;i < size;i+=16) decrypt_twofish_block(buf + i, K, S);
}
EXPORT void decrypt_twofish_cbc(u8 *restrict buf, const size_t size, const u8 *restrict key, const size_t ksize, const u8 *iv) {
    u32 S[0x400];
    u32 K[40];
    twofish_init(key, ksize, K, S);
    u8 last[16];
    memcpy(last, iv, 16);

    for (size_t i=0;i < size;i+=16) {
        u8 tmp[16];
        memcpy(tmp, buf + i, 16);
        decrypt_twofish_block(buf + i, K, S);
        for (u8 j=0;j < 16;j++) buf[i + j] ^= last[j];
        memcpy(last, tmp, 16);
    }
}

EXPORT s8 hash_crc_init(u8 *restrict t, const u32 size, const u64 poly, const s8 reflect) {
    if (size % 8 || size == 0 || size > 64) return -1;
    const u64 mm = MASK(size);
    const u8 ref = reflect != 0;
    u64 pol = poly & mm;
    if (ref) pol = REFLECT(pol, size);

    t[0] = ref;
    write32(size, t + 1);

    if (ref) {
        for (u16 b=0;b < 256;b++) {
            u64 crc = b;
            for (u8 i=0;i < 8;i++) {
                if (crc & 1) crc = (crc >> 1) ^ pol;
                else crc >>= 1;
            }
            write64(crc & mm, t + 5 + b * 8);
        }
    } else {
        const u64 cm = 1ULL << (size - 1);
        const size_t sh = (size < 8) ? 0 : (size - 8);
        for (u16 b=0;b < 256;b++) {
            u64 crc = (u64)b << sh;
            for (u8 i=0;i < 8;i++) {
                if (crc & cm) crc = (crc << 1) ^ pol;
                else crc <<= 1;
            }
            write64(crc & mm, t + 5 + b * 8);
        }
    }

    return 0;
}
EXPORT u64 hash_crc(const u8 *restrict src, const u32 size, const u8 *restrict t,
                         u64 init, u64 xor, const u64 value, const s8 has_value) {
    const s8 ref = t[0];
    const u32 sizei = read32(t + 1);
    const u64 mm = (sizei == 64) ? ~0ULL : (1ULL << sizei) - 1;
    init &= mm;
    xor &= mm;

    u64 h;
    if (has_value) h = (value & mm) ^ xor;
    else h = init;
    if (ref)
        for (size_t p=0;p < size;p++)
            h = (h >> 8) ^ read64(t + 5 + ((h ^ src[p]) & 0xFF) * 8);
    else {
        const size_t sh = (sizei < 8) ? 0 : (sizei - 8);
        for (size_t p=0;p < size;p++)
            h = ((h << 8) & mm) ^ read64(t + 5 + ((src[p] ^ (h >> sh)) & 0xFF) * 8);
    }
    return h ^ xor;
}
EXPORT u64 hash_crc_minix(const u8 *restrict src, const u32 size, const u8 *restrict t,
                               u64 init, u64 xor, const u64 value, const s8 has_value) {
    const s8 ref = t[0];
    const u32 sizei = read32(t + 1);
    const u64 mm = (sizei == 64) ? ~0ULL : (1ULL << sizei) - 1;
    init &= mm;
    xor &= mm;

    u64 h;
    if (has_value) h = (value & mm) ^ xor;
    else h = init;

    if (sizei == 32) {
        u8 aux = 0;
        if (ref)
            for (size_t p=0;p < size;p++) {
                u8 ix = h ^ src[p];
                if (ix == 0) ix = aux++;
                h = (h >> 8) ^ read64(t + 5 + ix * 8);
            }
        else {
            const size_t sh = (sizei < 8) ? 0 : (sizei - 8);
            for (size_t p=0;p < size;p++) {
                u8 ix = src[p] ^ (h >> sh);
                if (ix == 0) ix = aux++;
                h = ((h << 8) & mm) ^ read64(t + 5 + ix * 8);
            }
        }
    } else if (sizei == 16) {
        if (ref)
            for (size_t p=0;p < size;p++)
                h = (h >> 8) ^ read64(t + 5 + (h & 0xFF) * 8) ^ src[p];
        else {
            const size_t sh = (sizei < 8) ? 0 : (sizei - 8);
            for (size_t p=0;p < size;p++)
                h = ((h << 8) & mm) ^ read64(t + 5 + ((h >> sh) & 0xFF) * 8) ^ src[p];
        }
    }
    return h ^ xor;
}
EXPORT u64 hash_fletcher(const u8 *restrict src, const size_t size, const u64 init,
                              const u8 bits, const u64 base, const u8 block_size) {
    const u8 s = bits / 2;
    u64 h1 = init & MASK(s);
    u64 h2 = (init >> s) & MASK(s);
    for (size_t p=0;p < size;p+=block_size) {
        h1 = (h1 + ((*(u64 *)(src + p)) & MASK(block_size * 8))) % base;
        h2 = (h2 + h1) % base;
    }
    return ((h2 << s) | h1) & MASK(bits);
}
EXPORT u32 hash_prng32(const u8 *restrict src, const size_t size, const u32 init, const u32 mult, const u32 add) {
    u32 h = init;
    for (size_t p=0;p < size;p++) h = h * mult + add + src[p];
    return h;
}
EXPORT u64 hash_prng64(const u8 *restrict src, const size_t size, const u64 init, const u64 mult, const u64 add) {
    u64 h = init;
    for (size_t p=0;p < size;p++) h = h * mult + add + src[p];
    return h;
}

EXPORT u32 hash_pivotal(const u8 *restrict src, const size_t size) {
    u32 h = 1;

    for (size_t p=0;p < size;p++) {
        u8 b = src[p];
        for (int i=0;i < 8;i++)
            h = (h << 1) | (((h >> 21) ^ (h >> 1) ^ h ^ (h >> 31) ^ (b >> i)) & 1);
    }

    return h;
}
EXPORT u32 hash_super_fast_le(const u8 *restrict src, const size_t size) {
    if (size == 0) return 0;

    u32 h = (u32)size;
    u8 rem = size & 3;
    size_t len = size >> 2;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        h += read16le(s);s+=2;
        h = (h << 16) ^ ((read16le(s) << 11) ^ h);s+=2;
        h += h >> 11;
    }

    switch (rem) {
        case 3:
            h += read16le(s);s+=2;
            h ^= (h << 16) ^ ((u32)(s8)s[0] << 18);
            h += h >> 11;
            break;
        case 2:
            h += read16le(s);s+=2;
            h ^= h << 11;
            h += h >> 17;
            break;
        case 1:
            h += (u32)(s8)s[0];
            h ^= h << 10;
            h += h >> 1;
            break;
    }

    h ^= h << 3;
    h += h >> 5;
    h ^= h << 4;
    h += h >> 17;
    h ^= h << 25;
    h += h >> 6;

    return h;
}
EXPORT u32 hash_super_fast_be(const u8 *restrict src, const size_t size) {
    if (size == 0) return 0;

    u32 h = (u32)size;
    u8 rem = size & 3;
    size_t len = size >> 2;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        h += read16be(s);s+=2;
        h = (h << 16) ^ ((read16be(s) << 11) ^ h);s+=2;
        h += h >> 11;
    }

    switch (rem) {
        case 3:
            h += read16be(s);s+=2;
            h ^= (h << 16) ^ ((u32)(s8)s[0] << 18);
            h += h >> 11;
            break;
        case 2:
            h += read16be(s);s+=2;
            h ^= h << 11;
            h += h >> 17;
            break;
        case 1:
            h += (u32)(s8)s[0];
            h ^= h << 10;
            h += h >> 1;
            break;
    }

    h ^= h << 3;
    h += h >> 5;
    h ^= h << 4;
    h += h >> 17;
    h ^= h << 25;
    h += h >> 6;

    return h;
}
EXPORT u32 hash_elf(const u8 *restrict src, const size_t size) {
    u32 h = 0;
    u32 hi;
    for (size_t p=0;p < size;p++) {
        h = (h << 4) + src[p];
        if (hi = h & 0xf0000000)
            h ^= hi >> 24;
        h &= ~hi;
    }
    return h;
}
EXPORT u32 hash_ap(const u8 *restrict src, const size_t size) {
    u32 h = 0xAAAAAAAA;
    for (size_t p=0;p < size;p++) {
        h ^= ((p & 1) == 0) ? (  (h <<  7) ^  src[p] * (h >> 3)) :
                              (~((h << 11) + (src[p] ^ (h >> 5))));
    }
    return h;
}
EXPORT u32 hash_murmur2_le(const u8 *restrict src, const size_t size, const u32 seed) {
    u32 h = seed ^ (u32)size;
    u8 rem = size & 3;
    size_t len = size >> 2;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        u32 k = read32le(s);s+=4;
        k *= MURMUR2_32_M;
        k ^= k >> 24;
        h = (h * MURMUR2_32_M) ^ (k * MURMUR2_32_M);
    }

    switch (rem) {
        case 3: h ^= s[2] << 16;
        case 2: h ^= s[1] << 8;
        case 1: h ^= s[0];
                h *= MURMUR2_32_M;
    }

    h ^= h >> 13;
    h *= MURMUR2_32_M;
    h ^= h >> 15;
    return h;
}
EXPORT u32 hash_murmur2_be(const u8 *restrict src, const size_t size, const u32 seed) {
    u32 h = seed ^ (u32)size;
    u8 rem = size & 3;
    size_t len = size >> 2;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        u32 k = read32be(s);s+=4;
        k *= MURMUR2_32_M;
        k ^= k >> 24;
        h = (h * MURMUR2_32_M) ^ (k * MURMUR2_32_M);
    }

    switch (rem) {
        case 3: h ^= s[2] << 16;
        case 2: h ^= s[1] << 8;
        case 1: h ^= s[0];
                h *= MURMUR2_32_M;
    }

    h ^= h >> 13;
    h *= MURMUR2_32_M;
    h ^= h >> 15;
    return h;
}
EXPORT u32 hash_murmur2A_le(const u8 *restrict src, const size_t size, const u32 seed) {
    u32 h = seed;
    u8 rem = size & 3;
    size_t len = size >> 2;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        u32 k = read32le(s);s+=4;
        k *= MURMUR2_32_M;
        k ^= k >> 24;
        h = (h * MURMUR2_32_M) ^ (k * MURMUR2_32_M);
    }

    u32 t = 0;
    switch (rem) {
        case 3: t ^= s[2] << 16;
        case 2: t ^= s[1] << 8;
        case 1: t ^= s[0];
    }

    t *= MURMUR2_32_M;
    t ^= t >> 24;
    h = (h * MURMUR2_32_M) ^ (t * MURMUR2_32_M);
    u32 l = (u32)size;
    l *= MURMUR2_32_M;
    l ^= l >> 24;
    h = (h * MURMUR2_32_M) ^ (l * MURMUR2_32_M);

    h ^= h >> 13;
    h *= MURMUR2_32_M;
    h ^= h >> 15;

    return h;
}
EXPORT u32 hash_murmur2A_be(const u8 *restrict src, const size_t size, const u32 seed) {
    u32 h = seed;
    u8 rem = size & 3;
    size_t len = size >> 2;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        u32 k = read32be(s);s+=4;
        k *= MURMUR2_32_M;
        k ^= k >> 24;
        h = (h * MURMUR2_32_M) ^ (k * MURMUR2_32_M);
    }

    u32 t = 0;
    switch (rem) {
        case 3: t ^= s[2] << 16;
        case 2: t ^= s[1] << 8;
        case 1: t ^= s[0];
    }

    t *= MURMUR2_32_M;
    t ^= t >> 24;
    h = (h * MURMUR2_32_M) ^ (t * MURMUR2_32_M);
    u32 l = (u32)size;
    l *= MURMUR2_32_M;
    l ^= l >> 24;
    h = (h * MURMUR2_32_M) ^ (l * MURMUR2_32_M);

    h ^= h >> 13;
    h *= MURMUR2_32_M;
    h ^= h >> 15;

    return h;
}
EXPORT u64 hash_murmur2_64A_le(const u8 *restrict src, const size_t size, const u64 seed) {
    u64 h = seed ^ ((u64)size * MURMUR2_64_M);
    u8 rem = size & 7;
    size_t len = size >> 3;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        u64 k = read64le(s);s+=8;
        k *= MURMUR2_64_M;
        k ^= k >> 47;
        h = (h ^ (k * MURMUR2_64_M)) * MURMUR2_64_M;
    }

    switch (rem) {
        case 7: h ^= (u64)s[6] << 48;
        case 6: h ^= (u64)s[5] << 40;
        case 5: h ^= (u64)s[4] << 32;
        case 4: h ^= (u64)s[3] << 24;
        case 3: h ^= s[2] << 16;
        case 2: h ^= s[1] << 8;
        case 1: h ^= s[0];
                h *= MURMUR2_64_M;
    }

    h ^= h >> 47;
    h *= MURMUR2_64_M;
    h ^= h >> 47;
    return h;
}
EXPORT u64 hash_murmur2_64A_be(const u8 *restrict src, const size_t size, const u64 seed) {
    u64 h = seed ^ ((u64)size * MURMUR2_64_M);
    u8 rem = size & 7;
    size_t len = size >> 3;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        u64 k = read64be(s);s+=8;
        k *= MURMUR2_64_M;
        k ^= k >> 47;
        h = (h ^ (k * MURMUR2_64_M)) * MURMUR2_64_M;
    }

    switch (rem) {
        case 7: h ^= (u64)s[6] << 48;
        case 6: h ^= (u64)s[5] << 40;
        case 5: h ^= (u64)s[4] << 32;
        case 4: h ^= (u64)s[3] << 24;
        case 3: h ^= s[2] << 16;
        case 2: h ^= s[1] << 8;
        case 1: h ^= s[0];
                h *= MURMUR2_64_M;
    }

    h ^= h >> 47;
    h *= MURMUR2_64_M;
    h ^= h >> 47;
    return h;
}
EXPORT u64 hash_murmur2_64B_le(const u8 *restrict src, const size_t size, const u64 seed) {
    u32 h1 = (u32)seed ^ (u32)size;
    u32 h2 = (u32)(seed >> 32);
    u8 rem = size & 7;
    size_t len = size >> 3;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        u32 k1 = read32le(s);s+=4;
        k1 *= MURMUR2_32_M;
        k1 ^= k1 >> 24;
        h1 = (h1 * MURMUR2_32_M) ^ (k1 * MURMUR2_32_M);
        u32 k2 = read32le(s);s+=4;
        k2 *= MURMUR2_32_M;
        k2 ^= k2 >> 24;
        h2 = (h2 * MURMUR2_32_M) ^ (k2 * MURMUR2_32_M);
    }

    if (rem >= 4) {
        u32 k1 = read32le(s);s+=4;
        k1 *= MURMUR2_32_M;
        k1 ^= k1 >> 24;
        h1 = (h1 * MURMUR2_32_M) ^ (k1 * MURMUR2_32_M);
        rem -= 4;
    }

    switch (rem) {
        case 3: h2 ^= s[2] << 16;
        case 2: h2 ^= s[1] << 8;
        case 1: h2 ^= s[0];
                h2 *= MURMUR2_32_M;
    }

    h1 ^= h2 >> 18;h1 *= MURMUR2_32_M;
    h2 ^= h1 >> 22;h2 *= MURMUR2_32_M;
    h1 ^= h2 >> 17;h1 *= MURMUR2_32_M;
    h2 ^= h1 >> 19;h2 *= MURMUR2_32_M;

    u64 h = h1;
    return (h << 32) | h2;
}
EXPORT u64 hash_murmur2_64B_be(const u8 *restrict src, const size_t size, const u64 seed) {
    u32 h1 = (u32)seed ^ (u32)size;
    u32 h2 = (u32)(seed >> 32);
    u8 rem = size & 7;
    size_t len = size >> 3;
    const u8 *restrict s = src;

    for (;len > 0;len--) {
        u32 k1 = read32be(s);s+=4;
        k1 *= MURMUR2_32_M;
        k1 ^= k1 >> 24;
        h1 = (h1 * MURMUR2_32_M) ^ (k1 * MURMUR2_32_M);
        u32 k2 = read32be(s);s+=4;
        k2 *= MURMUR2_32_M;
        k2 ^= k2 >> 24;
        h2 = (h2 * MURMUR2_32_M) ^ (k2 * MURMUR2_32_M);
    }

    if (rem >= 4) {
        u32 k1 = read32be(s);s+=4;
        k1 *= MURMUR2_32_M;
        k1 ^= k1 >> 24;
        h1 = (h1 * MURMUR2_32_M) ^ (k1 * MURMUR2_32_M);
        rem -= 4;
    }

    switch (rem) {
        case 3: h2 ^= s[2] << 16;
        case 2: h2 ^= s[1] << 8;
        case 1: h2 ^= s[0];
                h2 *= MURMUR2_32_M;
    }

    h1 ^= h2 >> 18;h1 *= MURMUR2_32_M;
    h2 ^= h1 >> 22;h2 *= MURMUR2_32_M;
    h1 ^= h2 >> 17;h1 *= MURMUR2_32_M;
    h2 ^= h1 >> 19;h2 *= MURMUR2_32_M;

    u64 h = h1;
    return (h << 32) | h2;
}
EXPORT u32 hash_empire_magic(const u8 *restrict src, const size_t size, const s8 end) {
    u32 h = size * 0x1EEF;

    u8 ss = (size < 4) ? size : 4;
    size_t off = end ? (size - ss) : 0;
    for (u8 i=0;i < ss;i++) h += src[off + i] << (24 - i*8);
    for (size_t p=0;p < size;p++) h += src[p] * 0x2F;

    return h % 0x3CB;
}
EXPORT u32 hash_westwood(const u32 *restrict src, const size_t size) {
    u32 h = 0;
    for (size_t p=0;p < size;p++) h = ROT32L(h, 1) + src[p];
    return h;
}
EXPORT u32 hash_fnv1_32(const u8 *restrict src, const size_t size, const u32 seed, const u32 prime) {
    u32 h = seed;
    for (size_t p=0;p < size;p++) h = (h * prime) ^ src[p];
    return h;
}
EXPORT u32 hash_fnv1a_32(const u8 *restrict src, const size_t size, const u32 seed, const u32 prime) {
    u32 h = seed;
    for (size_t p=0;p < size;p++) h = (h ^ src[p]) * prime;
    return h;
}
EXPORT u64 hash_fnv1_64(const u8 *restrict src, const size_t size, const u64 seed, const u64 prime) {
    u64 h = seed;
    for (size_t p=0;p < size;p++) h = (h * prime) ^ src[p];
    return h;
}
EXPORT u64 hash_fnv1a_64(const u8 *restrict src, const size_t size, const u64 seed, const u64 prime) {
    u64 h = seed;
    for (size_t p=0;p < size;p++) h = (h ^ src[p]) * prime;
    return h;
}
EXPORT uint128_t hash_fnv1_128(const u8 *restrict src, const size_t size, const uint128_t seed, const uint128_t prime) {
    uint128_t h = seed;
    for (size_t p=0;p < size;p++) h = uint128_xor(uint128_mul1(h, prime), src[p]);
    return h;
}
EXPORT uint128_t hash_fnv1a_128(const u8 *restrict src, const size_t size, const uint128_t seed, const uint128_t prime) {
    uint128_t h = seed;
    for (size_t p=0;p < size;p++) h = uint128_mul1(uint128_xor(h, src[p]), prime);
    return h;
}
EXPORT u32 hash_sdbm(const u8 *restrict src, const size_t size, const u32 init, const u32 seed) {
    u32 h = init;
    for (size_t p=0;p < size;p++) h = (h + src[p]) * seed;
    return h;
}
EXPORT u32 hash_djb2(const u8 *restrict src, const size_t size, const u32 init) {
    u32 h = init;
    for (size_t p=0;p < size;p++) h = (h << 5) + h + src[p];
    return h;
}
EXPORT u32 hash_djb2a(const u8 *restrict src, const size_t size, const u32 init) {
    u32 h = init;
    for (size_t p=0;p < size;p++) h = ((h << 5) + h) ^ src[p];
    return h;
}
EXPORT u32 hash_joaat(const u8 *restrict src, const size_t size, const u32 init) {
    u32 h = init;
    for (size_t p=0;p < size;p++) {
        h += src[p];
        h += h << 10;
        h ^= h >> 6;
    }

    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
EXPORT u32 hash_tarzan(const u8 *restrict src, const size_t size) {
    u32 h = 0;
    for (size_t p=0;p < size;p++) h += src[p] << ((p & 3) * 8);
    return h + size;
}
EXPORT u32 hash_luas(const u8 *restrict src, const size_t size) {
    const size_t stp = (size >> 5) + 1;
    u32 h = size;
    for (size_t p=size;p >= stp;p-=stp) h ^= h * 0x20 + (h >> 2) + src[p - 1];
    return h;
}
EXPORT u16 hash_bsdsum(const u8 *restrict src, const size_t size, const u16 init) {
    u16 h = init;
    for (size_t p=0;p < size;p++) h = ROT16R(h, 1) + src[p];
    return h;
}
EXPORT u16 hash_sysvsum(const u8 *restrict src, const size_t size) {
    u32 s = SUMB(src, size);
    u32 r = (s & 0xFFFF) + (s >> 16);
    return (r & 0xFFFF) + (r >> 16);
}
EXPORT u32 hash_pesum(const u8 *restrict src, const size_t size) {
    u32 h = 0;
    size_t p = 0;
    for (;p + 2 <= size;p += 2) {
        h += read16le(src + p);
        h = (h & 0xFFFF) + (h >> 16);
    }
    if (p < size) {
        h += src[p];
        h = (h & 0xFFFF) + (h >> 16);
    }
    h = (h & 0xFFFF) + (h >> 16);
    return ((h + (h >> 16)) & 0xFFFF) + size;
}
EXPORT u8 hash_rabin_fingerprint(const u8 *restrict src, const size_t size) {
    if (size == 0) return 0;
    size_t p = 0;
    u8 h = (src[p++] * 0x100) % 101;
    if (size == 1) return h;
    for (;p < size - 1;p++) h = (((h + src[p]) % 101) * 0x100) % 101;
    return (h + src[p]) % 101;
}
EXPORT u16 hash_ipv4(const u8 *restrict src, const size_t size) {
    u32 h = 0;
    size_t p = 0;
    for (;p + 2 <= size;p += 2)
        h += read16be(src + p);
    if (p < size) h += src[p];
    while (h >> 16) h = (h & 0xFFFF) + (h >> 16);
    return ~h;
}
EXPORT u32 hash_dek(const u8 *restrict src, const size_t size) {
    u32 h = size;
    for (size_t p=0;p < size;p++) h = ROT32L(h, 5) ^ src[p];
    return h;
}
EXPORT u32 hash_rs(const u8 *restrict src, const size_t size, const u32 init) {
    u32 a = RS_A;
    u32 h = init;
    for (size_t p=0;p < size;p++) {
        h = h * a + src[p];
        a *= RS_B;
    }
    return h;
}
EXPORT u32 hash_js(const u8 *restrict src, const size_t size, const u32 init) {
    u32 h = init;
    for (size_t p=0;p < size;p++)
        h ^= (h << 5) + src[p] + (h >> 2);
    return h;
}
EXPORT u64 hash_cyrb64(const u8 *restrict src, const size_t size, const u32 seed) {
    u32 h1 = CYRB53_H1 ^ seed;
    u32 h2 = CYRB53_H2 ^ seed;
    for (size_t p=0;p < size;p++) {
        h1 = (h1 ^ src[p]) * CYRB53_M1;
        h2 = (h2 ^ src[p]) * CYRB53_M2;
    }
    h1  = (h1 ^ (h1 >> 16)) * CYRB53_M3;
    h1 ^= (h2 ^ (h2 >> 13)) * CYRB53_M4;
    h2  = (h2 ^ (h2 >> 16)) * CYRB53_M3;
    h2 ^= (h1 ^ (h1 >> 13)) * CYRB53_M4;
    return ((u64)h2 << 32) | h1;
}
EXPORT u32 hash_tinysimple(const u8 *restrict src, const size_t size, const u32 init) {
    u32 h = init;
    for (size_t p=0;p < size;p++) h = (h ^ src[p]) * TSH_MUL;
    return h ^ (h >> 9);
}
EXPORT u32 hash_lookup2(const u8 *restrict src, const size_t size, const u32 init) {
    u32 a = GOLDEN_RATIO32, b = GOLDEN_RATIO32;
    u32 c = init;

    #define mix(a,b,c) {\
    a -= b;a -= c;a ^= (c>>13);\
    b -= c;b -= a;b ^= (a<<8 );\
    c -= a;c -= b;c ^= (b>>13);\
    a -= b;a -= c;a ^= (c>>12);\
    b -= c;b -= a;b ^= (a<<16);\
    c -= a;c -= b;c ^= (b>>5 );\
    a -= b;a -= c;a ^= (c>>3 );\
    b -= c;b -= a;b ^= (a<<10);\
    c -= a;c -= b;c ^= (b>>15);\
    }

    size_t p = 0;
    for (;p + 12 <= size;p += 12) {
        a += read32le(src + p + 0);
        b += read32le(src + p + 4);
        c += read32le(src + p + 8);
        mix(a,b,c);
    }

    c += size;
    switch (size - p) {
        case 11: c += src[p +10] << 24;
        case 10: c += src[p + 9] << 16;
        case 9:  c += src[p + 8] << 8;
        case 8:  b += src[p + 7] << 24;
        case 7:  b += src[p + 6] << 16;
        case 6:  b += src[p + 5] << 8;
        case 5:  b += src[p + 4];
        case 4:  a += src[p + 3] << 24;
        case 3:  a += src[p + 2] << 16;
        case 2:  a += src[p + 1] << 8;
        case 1:  a += src[p + 0];
    }
    mix(a,b,c);
    #undef mix
    return c;
}
EXPORT u64 hash_lookup3(const u8 *restrict src, const size_t size, const u64 init) {
    u32 a,b,c;
    a = b = c = DEADBEEF + size + (init & 0xFFFFFFFF);
    c += init >> 32;

    size_t p = 0;
    for (;p + 12 < size;p += 12) {
        a += read32le(src + p + 0);
        b += read32le(src + p + 4);
        c += read32le(src + p + 8);

        a -= c;a ^= ROT32L(c, 4);c += b;
        b -= a;b ^= ROT32L(a, 6);a += c;
        c -= b;c ^= ROT32L(b, 8);b += a;
        a -= c;a ^= ROT32L(c,16);c += b;
        b -= a;b ^= ROT32L(a,19);a += c;
        c -= b;c ^= ROT32L(b, 4);b += a;
    }

    switch (size - p) {
        case 12: c += src[p +11] << 24;
        case 11: c += src[p +10] << 16;
        case 10: c += src[p + 9] << 8;
        case 9:  c += src[p + 8];
        case 8:  b += src[p + 7] << 24;
        case 7:  b += src[p + 6] << 16;
        case 6:  b += src[p + 5] << 8;
        case 5:  b += src[p + 4];
        case 4:  a += src[p + 3] << 24;
        case 3:  a += src[p + 2] << 16;
        case 2:  a += src[p + 1] << 8;
        case 1:
            a += src[p + 0];
            break;
        case 0: return c | ((u64)b << 32);
    }

    c ^= b;c -= ROT32L(b,14);
    a ^= c;a -= ROT32L(c,11);
    b ^= a;b -= ROT32L(a,25);
    c ^= b;c -= ROT32L(b,16);
    a ^= c;a -= ROT32L(c, 4);
    b ^= a;b -= ROT32L(a,14);
    c ^= b;c -= ROT32L(b,24);
    return c | ((u64)b << 32);
}
EXPORT u8 hash_pkav_seed(const u32 src) {
    if (((src - 26) & MASK(32)) % 157) return 0;
    u32 v = src;
    u8 r = 0;
    for (u8 i=0;i < 10;i++) {
        r += v % 10;
        v /= 10;
    }
    return r;
}
EXPORT u64 hash_sum_rotl(const u8 *restrict src, const size_t size) {
    u64 a0=0,a1=0,a2=0,a3=0;
    size_t p = 0;
    for (;p + 4 <= size;p += 4) {
        a0 += ROT8L(src[p+0],1);
        a1 += ROT8L(src[p+1],1);
        a2 += ROT8L(src[p+2],1);
        a3 += ROT8L(src[p+3],1);
    }
    for (;p < size;p++)
        a0 += ROT8L(src[p],1);
    return a0 + a1 + a2 + a3;
}
EXPORT u64 hash_sum_rotr(const u8 *restrict src, const size_t size) {
    u64 a0=0,a1=0,a2=0,a3=0;
    size_t p = 0;
    for (;p + 4 <= size;p += 4) {
        a0 += ROT8R(src[p+0],1);
        a1 += ROT8R(src[p+1],1);
        a2 += ROT8R(src[p+2],1);
        a3 += ROT8R(src[p+3],1);
    }
    for (;p < size;p++)
        a0 += ROT8R(src[p],1);
    return a0 + a1 + a2 + a3;
}
EXPORT u8 hash_xor8(const u8 *restrict src, const size_t size, const u8 init) {
    u8 x0=0,x1=0,x2=0,x3=0;
    size_t p = 0;
    for (;p + 4 <= size;p += 4) {
        x0 ^= src[p+0];
        x1 ^= src[p+1];
        x2 ^= src[p+2];
        x3 ^= src[p+3];
    }
    for (;p < size;p++)
        x0 ^= src[p];
    return init ^ x0 ^ x1 ^ x2 ^ x3;
}

static inline u32 dha256_sigma0(u32 x) { return ROT32L(x, 7 ) ^ ROT32L(x, 22) ^ x; }
static inline u32 dha256_sigma1(u32 x) { return ROT32L(x, 13) ^ ROT32L(x, 27) ^ x; }
static inline void dha256_block(hash256_t *restrict H, const u32 buf[16]) {
    PHASH256_ABC(H);
    u32 W[0x40];
    for (int i=0;i < 0x10;i++) W[i] = SWAPBE32(buf[i]);
    for (int i=0x10;i < 0x40;i++)
        W[i] = dha256_sigma1(W[i-15]) + W[i-9] + dha256_sigma0(W[i-1]) + W[i-16];
    for (int i=0;i < 0x40;i++) {
        u32 t1 = (ROT32L(h, 19) ^ ROT32L(h, 29) ^ h) +
                        (f & g ^ g & h ^ f & h) + e + SHA256_K[i] + W[i];
        u32 t2 = (ROT32L(d, 11) ^ ROT32L(d, 25) ^ d) +
                        (~b & d ^ b & c) + a + SHA256_K[i] + W[i];
        a = b;
        b = ROT32L(c, 17);
        c = d;
        d = t1;
        e = f;
        f = ROT32L(g, 2);
        g = h;
        h = t2;
    }

    H->d[0] += a;
    H->d[1] += b;
    H->d[2] += c;
    H->d[3] += d;
    H->d[4] += e;
    H->d[5] += f;
    H->d[6] += g;
    H->d[7] += h;
}
EXPORT hash256_t hash_dha256(const u8 *restrict src, const size_t size) {
    hash256_t H;
    memcpy(H.d, SHA256_H0, sizeof(H.d));
    u32 tbuf[0x10];

    size_t p = 0;
    for (;p + 0x40 <= size;p+=0x40) {
        memcpy(tbuf, src + p, 0x40);
        dha256_block(&H, tbuf);
    }
    u8 buf[0x40] = {0};
    u8 c = size - p;
    memcpy(buf, src + p, c);
    md_pad64(buf, c, &H, SWAPBE64(size * 8), dha256_block);
    swapbe32_arr(H.d, 8);
    return H;
}

#define K SHA256_K
static inline u32 fork256_F(u32 x) { return x + (ROT32L(x, 7 ) ^ ROT32L(x, 22)); }
static inline u32 fork256_G(u32 x) { return x ^ (ROT32L(x, 13) + ROT32L(x, 27)); }
static inline void fork256_step(u32 *restrict W, const u32 v1, const u32 v2, const u32 v3, const u32 v4) {
    u32 t1 = fork256_G(W[4] + v2);
    u32 t2 = fork256_F(W[4] + v2 + v4);
    u32 t3 = fork256_F(W[0] + v1);
    u32 t4 = fork256_G(W[0] + v1 + v3);

    u32 t = (W[7] + ROT32L(t1, 21)) ^ ROT32L(t2, 17);
          W[7] = (W[6] + ROT32L(t1, 9 )) ^ ROT32L(t2, 5 );
          W[6] = (W[5] + t1) ^ t2;
          W[5] =  W[4] + v2 + v4;
          W[4] = (W[3] + ROT32L(t3, 17)) ^ ROT32L(t4, 21);
          W[3] = (W[2] + ROT32L(t3, 5 )) ^ ROT32L(t4, 9 );
          W[2] = (W[1] + t3) ^ t4;
          W[1] =  W[0] + v1 + v3;
          W[0] = t;
}
static inline void fork256_block(hash256_t *restrict H, const u32 buf[16]) {
    u32 D[0x10];
    for (int i=0;i < 0x10;i++) D[i] = SWAPBE32(buf[i]);
    u32 t1[0x10];u32 t2[0x10];u32 t3[0x10];u32 t4[0x10];
    memcpy(t1, H->d, sizeof(t1));memcpy(t2, H->d, sizeof(t2));
    memcpy(t3, H->d, sizeof(t3));memcpy(t4, H->d, sizeof(t4));

    fork256_step(t1, D[0 ], D[1 ], K[0 ], K[1 ]);
    fork256_step(t1, D[2 ], D[3 ], K[2 ], K[3 ]);
    fork256_step(t1, D[4 ], D[5 ], K[4 ], K[5 ]);
    fork256_step(t1, D[6 ], D[7 ], K[6 ], K[7 ]);
    fork256_step(t1, D[8 ], D[9 ], K[8 ], K[9 ]);
    fork256_step(t1, D[10], D[11], K[10], K[11]);
    fork256_step(t1, D[12], D[13], K[12], K[13]);
    fork256_step(t1, D[14], D[15], K[14], K[15]);

    fork256_step(t2, D[14], D[15], K[15], K[14]);
    fork256_step(t2, D[11], D[9 ], K[13], K[12]);
    fork256_step(t2, D[8 ], D[10], K[11], K[10]);
    fork256_step(t2, D[3 ], D[4 ], K[9 ], K[8 ]);
    fork256_step(t2, D[2 ], D[13], K[7 ], K[6 ]);
    fork256_step(t2, D[0 ], D[5 ], K[5 ], K[4 ]);
    fork256_step(t2, D[6 ], D[7 ], K[3 ], K[2 ]);
    fork256_step(t2, D[12], D[1 ], K[1 ], K[0 ]);

    fork256_step(t3, D[7 ], D[6 ], K[1 ], K[0 ]);
    fork256_step(t3, D[10], D[14], K[3 ], K[2 ]);
    fork256_step(t3, D[13], D[2 ], K[5 ], K[4 ]);
    fork256_step(t3, D[9 ], D[12], K[7 ], K[6 ]);
    fork256_step(t3, D[11], D[4 ], K[9 ], K[8 ]);
    fork256_step(t3, D[15], D[8 ], K[11], K[10]);
    fork256_step(t3, D[5 ], D[0 ], K[13], K[12]);
    fork256_step(t3, D[1 ], D[3 ], K[15], K[14]);

    fork256_step(t4, D[5 ], D[12], K[14], K[15]);
    fork256_step(t4, D[1 ], D[8 ], K[12], K[13]);
    fork256_step(t4, D[15], D[0 ], K[10], K[11]);
    fork256_step(t4, D[13], D[11], K[8 ], K[9 ]);
    fork256_step(t4, D[3 ], D[10], K[6 ], K[7 ]);
    fork256_step(t4, D[9 ], D[2 ], K[4 ], K[5 ]);
    fork256_step(t4, D[7 ], D[14], K[2 ], K[3 ]);
    fork256_step(t4, D[4 ], D[6 ], K[0 ], K[1 ]);

    for (int i=0;i < 8;i++)
        H->d[i] += (t1[i] + t2[i]) ^ (t3[i] + t4[i]);
}
EXPORT hash256_t hash_fork256(const u8 *restrict src, const size_t size) {
    hash256_t H;
    memcpy(H.d, SHA256_H0, sizeof(H.d));
    u32 tbuf[0x10];

    size_t p = 0;
    for (;p + 0x40 <= size;p+=0x40) {
        memcpy(tbuf, src + p, 0x40);
        fork256_block(&H, tbuf);
    }
    u8 buf[0x40] = {0};
    u8 c = size - p;
    memcpy(buf, src + p, c);
    md_pad64(buf, c, &H, SWAPBE64(size * 8), fork256_block);
    swapbe32_arr(H.d, 8);
    return H;
}
#undef K

static inline void echo_block(u32 *restrict V, const s8 big, uint128_t C, const u32 *restrict buf) {
    uint128_t K = uint128_cpy(C);
    u32 W[0x40];
    const int Vsize = big ? 0x20 : 0x10;
    memcpy(W, V, sizeof(u32) * Vsize);
    for (int i=0;i < 0x40 - Vsize;i++) W[i + Vsize] = SWAPLE32(buf[i]);

    for (int i=0;i < (big ? 10 : 8);i++) {
        for (int j=0;j < 0x40;j+=4) {
            u32 y0,y1,y2,y3;
            aes_tbox(W[j+0],W[j+1],W[j+2],W[j+3],&y0,&y1,&y2,&y3);
            aes_tbox(y0 ^ uint128_32(K,0), y1 ^ uint128_32(K,1),
                     y2 ^ uint128_32(K,2), y3 ^ uint128_32(K,3),
                     W + j, W + j + 1, W + j + 2, W + j + 3);
            uint128_addp(&K, 1);
        }
        shiftlx_arr32(W, 4, 0x10, 4);
        shiftlx_arr32(W, 5, 0x10, 4);
        shiftlx_arr32(W, 6, 0x10, 4);
        shiftlx_arr32(W, 7, 0x10, 4);
        swap_arr32(W, 0x08, 0x28);swap_arr32(W, 0x18, 0x38);
        swap_arr32(W, 0x09, 0x29);swap_arr32(W, 0x19, 0x39);
        swap_arr32(W, 0x0A, 0x2A);swap_arr32(W, 0x1A, 0x3A);
        swap_arr32(W, 0x0B, 0x2B);swap_arr32(W, 0x1B, 0x3B);
        shiftrx_arr32(W, 0xC, 0x10, 4);
        shiftrx_arr32(W, 0xD, 0x10, 4);
        shiftrx_arr32(W, 0xE, 0x10, 4);
        shiftrx_arr32(W, 0xF, 0x10, 4);
        aes_mix(W, 0,  1,  2,  3);
        aes_mix(W, 4,  5,  6,  7);
        aes_mix(W, 8,  9,  10, 11);
        aes_mix(W, 12, 13, 14, 15);
    }

    if (big) {
        for (int i=0;i < 0x20;i++)
            V[i] ^= SWAPLE32(buf[i]) ^ W[i] ^ W[i + 0x20];
    } else {
        for (int i=0;i < 0x10;i++) {
            V[i] ^= SWAPLE32(buf[i + 0x00]) ^ SWAPLE32(buf[i + 0x10]) ^ SWAPLE32(buf[i + 0x20])
                ^ W[i] ^ W[i + 0x10] ^ W[i + 0x20] ^ W[i + 0x30];
        }
    }
}
EXPORT hash512_t hash_echo(const u8 *restrict src, const size_t size, const u16 bits) {
    const s8 big = (bits > 0x100) ? 1 : 0;
    const u8 block_size = big ? 0x80 : 0xC0;

    u32 tbuf[0x30];
    u32 V[0x20] = {0};
    for (int i=0;i < (big ? 8 : 4);i++) V[i*4] = bits;
    uint128_t C = uint128(0, 0);

    size_t p = 0;
    for (;p + block_size <= size;p+=block_size) {
        uint128_addp(&C, block_size * 8);
        memcpy(tbuf, src + p, block_size);
        echo_block(V, big, C, tbuf);
    }

    u16 c = size - p;
    uint128_addp(&C, c * 8);
    u8 buf[0xC0] = {0};
    memcpy(buf, src + p, c);
    buf[c++] = 0x80;
    if (c > block_size - 0x12) {
        memcpy(tbuf, buf, block_size);
        echo_block(V, big, C, tbuf);
        c = 0;
        for (int i=0;i < block_size - 0x12;i++) buf[i] = 0;
    }
    buf[block_size - 0x12] = bits & 0xFF;
    buf[block_size - 0x11] = bits >> 8;
    memcpy(tbuf, buf, block_size);
    u64 tCv = SWAPLE64(C.l);
    memcpy(tbuf + block_size / 4 - 4, &tCv, 8);
    tCv = SWAPLE64(C.h);
    memcpy(tbuf + block_size / 4 - 2, &tCv, 8);
    if (c == 0 || c == 1) C = uint128(0, 0);
    echo_block(V, big, C, tbuf);

    hash512_t h;
    for (int i=0;i < bits / 32;i++) h.d[i] = SWAPLE32(V[i]);
    return h;
}

static inline u32 sparkle_ELL(const u32 x) {
    return ROT32R(x ^ (x << 16), 16);
}
static inline void sparkle_opt(u32 *restrict W, const u16 s, const u8 r) {
    for (int i=0;i < r;i++) {
        W[1] ^= SPARKLE_RCON[i & 7];
        W[3] ^= i;

        for (int j=0;j < s*2;j+=2) {
            const u32 rc = SPARKLE_RCON[j / 2];
            W[j] += ROT32R(W[j + 1], 31);
            W[j + 1] ^= ROT32R(W[j], 24);
            W[j] ^= rc;

            W[j] += ROT32R(W[j + 1], 17);
            W[j + 1] ^= ROT32R(W[j], 17);
            W[j] ^= rc;

            W[j] += W[j + 1];
            W[j + 1] ^= ROT32R(W[j], 31);
            W[j] ^= rc;

            W[j] += ROT32R(W[j + 1], 24);
            W[j + 1] ^= ROT32R(W[j], 16);
            W[j] ^= rc;
        }

        u32 t0 = W[0];u32 t1 = W[1];
        u32 x0 = t0;u32 y0 = t1;
        for (int j=2;j < s;j+=2) {
            t0 ^= W[j];
            t1 ^= W[j + 1];
        }
        t0 = sparkle_ELL(t0);
        t1 = sparkle_ELL(t1);
        for (int j=2;j < s;j+=2) {
            W[j - 2] = W[j + s] ^ W[j] ^ t1;
            W[j + s] = W[j];
            W[j - 1] = W[j + s + 1] ^ W[j + 1] ^ t0;
            W[j + s + 1] = W[j + 1];
        }
        W[s - 2] = W[s] ^ x0 ^ t1;
        W[s] = x0;
        W[s - 1] = W[s + 1] ^ y0 ^ t0;
        W[s + 1] = y0;
    }
}
EXPORT hash512_t hash_esch(const u8 *restrict src, const size_t size,
                           const u16 digtl, const u16 statl, const u16 ratel,
                           const u8 bigc, const u8 slic) {
    const u16 state_bs = statl / 64;
    const u16 state_ws = statl / 32;
    const u16 rate_ws = ratel / 32;
    const u16 rate_bs = ratel / 8;
    const u16 dig_bs = digtl / 8;

    u32 t0,t1;
    size_t il = size;
    size_t ip = 0;
    u32 W[0x10] = {0};

    while (il > rate_bs) {
        t0 = 0;t1 = 0;
        for (int i=0;i < rate_ws;i+=2) {
            t0 ^= read32le(src + ip + i * 4);
            t1 ^= read32le(src + ip + i * 4 + 4);
        }
        t0 = sparkle_ELL(t0);
        t1 = sparkle_ELL(t1);
        for (int i=0;i < rate_ws;i+=2) {
            W[i] ^= read32le(src + ip + i * 4) ^ t1;
            W[i + 1] ^= read32le(src + ip + i * 4 + 4) ^ t0;
        }
        for (int i=rate_ws;i < state_bs;i+=2) {
            W[i] ^= t1;
            W[i + 1] ^= t0;
        }
        sparkle_opt(W, state_bs, slic);
        il -= rate_bs;ip += rate_bs;
    }
    W[state_bs - 1] ^= (il < rate_bs) ? 0x1000000 : 0x2000000;
    u32 buf[8] = {0};
    memcpy(buf, src + ip, il);
    if (il < rate_bs) buf[il >> 2] |= 0x80U << ((il & 3) * 8);
    t0 = 0;t1 = 0;
    for (int i=0;i < rate_ws;i+=2) {
        t0 ^= buf[i];
        t1 ^= buf[i + 1];
    }
    t0 = sparkle_ELL(t0);
    t1 = sparkle_ELL(t1);
    for (int i=0;i < rate_ws;i+=2) {
        W[i] ^= buf[i] ^ t1;
        W[i + 1] ^= buf[i + 1] ^ t0;
    }
    for (int i=rate_ws;i < state_bs;i+=2) {
        W[i] ^= t1;
        W[i + 1] ^= t0;
    }
    sparkle_opt(W, state_bs, bigc);

    hash512_t ret;
    memcpy(ret.d, W, state_ws * 4);
    u16 op = rate_bs;
    while (op < dig_bs) {
        sparkle_opt(W, state_bs, slic);
        u32 l = (dig_bs - op) / 4;
        if (l > rate_ws) l = rate_ws;
        memcpy(ret.d + op / 4, W, l * 4);
        op += rate_bs;
    }
    return ret;
}

static inline void fugue_smix(u32 *restrict S , const u32 i0, const u32 i1, const u32 i2, const u32 i3) {
    #define M0 FUGUE_MIX0
    #define M1 FUGUE_MIX1
    #define M2 FUGUE_MIX2
    #define M3 FUGUE_MIX3
    u32 c0,c1,c2,c3,r0,r1,r2,r3,t,xt;

    xt = S[i0];
    c0  = M0[(xt >> 24) & 0xFF];
    t   = M1[(xt >> 16) & 0xFF];
    c0 ^= t;r1 = t;
    t   = M2[(xt >>  8) & 0xFF];
    c0 ^= t;r2 = t;
    t   = M3[(xt >>  0) & 0xFF];
    c0 ^= t;r3 = t;

    xt = S[i1];
    t   = M0[(xt >> 24) & 0xFF];
    c1  = t;r0 = t;
    c1 ^= M1[(xt >> 16) & 0xFF];
    t   = M2[(xt >>  8) & 0xFF];
    c1 ^= t;r2 ^= t;
    t   = M3[(xt >>  0) & 0xFF];
    c1 ^= t;r3 ^= t;

    xt = S[i2];
    t   = M0[(xt >> 24) & 0xFF];
    c2  = t;r0 ^= t;
    t   = M1[(xt >> 16) & 0xFF];
    c2 ^= t;r1 ^= t;
    c2 ^= M2[(xt >>  8) & 0xFF];
    t   = M3[(xt >>  0) & 0xFF];
    c2 ^= t;r3 ^= t;

    xt = S[i3];
    t   = M0[(xt >> 24) & 0xFF];
    c3  = t;r0 ^= t;
    t   = M1[(xt >> 16) & 0xFF];
    c3 ^= t;r1 ^= t;
    t   = M2[(xt >>  8) & 0xFF];
    c3 ^= t;r2 ^= t;
    c3 ^= M3[(xt >>  0) & 0xFF];

    S[i0] = ((c0 ^ (r0 <<  0)) & 0xFF000000)
          | ((c1 ^ (r1 <<  0)) & 0x00FF0000)
          | ((c2 ^ (r2 <<  0)) & 0x0000FF00)
          | ((c3 ^ (r3 <<  0)) & 0x000000FF);
    S[i1] = ((c1 ^ (r0 <<  8)) & 0xFF000000)
          | ((c2 ^ (r1 <<  8)) & 0x00FF0000)
          | ((c3 ^ (r2 <<  8)) & 0x0000FF00)
          | ((c0 ^ (r3 >> 24)) & 0x000000FF);
    S[i2] = ((c2 ^ (r0 << 16)) & 0xFF000000)
          | ((c3 ^ (r1 << 16)) & 0x00FF0000)
          | ((c0 ^ (r2 >> 16)) & 0x0000FF00)
          | ((c1 ^ (r3 >> 16)) & 0x000000FF);
    S[i3] = ((c3 ^ (r0 << 24)) & 0xFF000000)
          | ((c0 ^ (r1 >>  8)) & 0x00FF0000)
          | ((c1 ^ (r2 >>  8)) & 0x0000FF00)
          | ((c2 ^ (r3 >>  8)) & 0x000000FF);

    #undef M0
    #undef M1
    #undef M2
    #undef M3
}
static inline void fugue_cmix(u32 *restrict S, const u32 size) {
    S[ 0] ^= S[4];
    S[ 1] ^= S[5];
    S[ 2] ^= S[6];
    const u32 o = size / 2;
    S[o+0] ^= S[4];
    S[o+1] ^= S[5];
    S[o+2] ^= S[6];
}
#define O(x) ((x) + 30 - o) % 30
static inline void fugue2xx_block(u32 *restrict S ,u32 *restrict rshift, u32 d) {
    const u32 o = *rshift * 6;
    S[O(10)] ^= S[O(0 )];
    S[O(0 )] = d;
    S[O(8 )] ^= S[O(0 )];
    S[O(1 )] ^= S[O(24)];
    S[O(27)] ^= S[O(1 )];
    S[O(28)] ^= S[O(2 )];
    S[O(29)] ^= S[O(3 )];
    S[O(12)] ^= S[O(1 )];
    S[O(13)] ^= S[O(2 )];
    S[O(14)] ^= S[O(3 )];
    fugue_smix(S, O(27), O(28), O(29), O(0 ));
    S[O(24)] ^= S[O(28)];
    S[O(25)] ^= S[O(29)];
    S[O(26)] ^= S[O(0 )];
    S[O(9 )] ^= S[O(28)];
    S[O(10)] ^= S[O(29)];
    S[O(11)] ^= S[O(0 )];
    fugue_smix(S, O(24), O(25), O(26), O(27));
    *rshift = (*rshift + 1) % 5;
}
#undef O
#define O(x) ((x) + 36 - o) % 36
static inline void fugue384_block(u32 *restrict S ,u32 *restrict rshift, u32 d) {
    const u32 o = *rshift * 9;
    S[O(16)] ^= S[O(0 )];
    S[O(0 )] = d;
    S[O(8 )] ^= S[O(0 )];
    S[O(1 )] ^= S[O(27)];
    S[O(4 )] ^= S[O(30)];
    S[O(33)] ^= S[O(1 )];
    S[O(34)] ^= S[O(2 )];
    S[O(35)] ^= S[O(3 )];
    S[O(15)] ^= S[O(1 )];
    S[O(16)] ^= S[O(2 )];
    S[O(17)] ^= S[O(3 )];
    fugue_smix(S, O(33), O(34), O(35), O(0 ));
    S[O(30)] ^= S[O(34)];
    S[O(31)] ^= S[O(35)];
    S[O(32)] ^= S[O(0 )];
    S[O(12)] ^= S[O(34)];
    S[O(13)] ^= S[O(35)];
    S[O(14)] ^= S[O(0 )];
    fugue_smix(S, O(30), O(31), O(32), O(33));
    S[O(27)] ^= S[O(31)];
    S[O(28)] ^= S[O(32)];
    S[O(29)] ^= S[O(33)];
    S[O(9 )] ^= S[O(31)];
    S[O(10)] ^= S[O(32)];
    S[O(11)] ^= S[O(33)];
    fugue_smix(S, O(27), O(28), O(29), O(30));
    *rshift = (*rshift + 1) % 4;
}
static inline void fugue512_block(u32 *restrict S ,u32 *restrict rshift, u32 d) {
    const u32 o = *rshift * 12;
    S[O(22)] ^= S[O(0 )];
    S[O(0 )] = d;
    S[O(8 )] ^= S[O(0 )];
    S[O(1 )] ^= S[O(24)];
    S[O(4 )] ^= S[O(27)];
    S[O(7 )] ^= S[O(30)];
    S[O(33)] ^= S[O(1 )];
    S[O(34)] ^= S[O(2 )];
    S[O(35)] ^= S[O(3 )];
    S[O(15)] ^= S[O(1 )];
    S[O(16)] ^= S[O(2 )];
    S[O(17)] ^= S[O(3 )];
    fugue_smix(S, O(33), O(34), O(35), O(0 ));
    S[O(30)] ^= S[O(34)];
    S[O(31)] ^= S[O(35)];
    S[O(32)] ^= S[O(0 )];
    S[O(12)] ^= S[O(34)];
    S[O(13)] ^= S[O(35)];
    S[O(14)] ^= S[O(0 )];
    fugue_smix(S, O(30), O(31), O(32), O(33));
    S[O(27)] ^= S[O(31)];
    S[O(28)] ^= S[O(32)];
    S[O(29)] ^= S[O(33)];
    S[O(9 )] ^= S[O(31)];
    S[O(10)] ^= S[O(32)];
    S[O(11)] ^= S[O(33)];
    fugue_smix(S, O(27), O(28), O(29), O(30));
    S[O(24)] ^= S[O(28)];
    S[O(25)] ^= S[O(29)];
    S[O(26)] ^= S[O(30)];
    S[O(6 )] ^= S[O(28)];
    S[O(7 )] ^= S[O(29)];
    S[O(8 )] ^= S[O(30)];
    fugue_smix(S, O(24), O(25), O(26), O(27));
    *rshift = (*rshift + 1) % 3;
}
#undef O
EXPORT hash512_t hash_fugue(const u8 *restrict src, const size_t size, const u16 bits) {
    u32 S[0x24] = {0};
    void (*fugue_block)(u32 *restrict S, u32 *restrict rshift, u32 d);
    switch (bits) {
    case 224:
        fugue_block = fugue2xx_block;
        memcpy(S + (30 - 7), FUGUE224_IV, 0x1C);
        break;
    case 256:
        fugue_block = fugue2xx_block;
        memcpy(S + (30 - 8), FUGUE256_IV, 0x20);
        break;
    case 384:
        fugue_block = fugue384_block;
        memcpy(S + (36 - 12), FUGUE384_IV, 0x30);
        break;
    case 512:
        fugue_block = fugue512_block;
        memcpy(S + (36 - 16), FUGUE512_IV, 0x40);
        break;
    }
    u32 rshift = 0;

    size_t ip = 0;
    for (;ip + 4 <= size;ip+=4) fugue_block(S, &rshift, read32be(src + ip));
    u8 l = size - ip;
    if (l > 0) {
        u32 d = 0;
        for (int i=0;i < l;i++) d = (d << 8) + src[ip + i];
        for (int i=l;i < 4;i++) d <<= 8;
        fugue_block(S, &rshift, d);
    }

    u64 c = size * 8;
    fugue_block(S, &rshift, c >> 32);
    fugue_block(S, &rshift, c & 0xFFFFFFFF);

    hash512_t h;
    u32 St[0x24];
    switch (bits) {
    case 224:
    case 256:
        arr32_swap(S, St, 0x1E, 6 * rshift);
        for (int i=0;i < 10;i++) {
            arr32_swap(S, St, 0x1E, 3);
            fugue_cmix(S, 0x1E);
            fugue_smix(S, 0, 1, 2, 3);
        }
        for (int i=0;i < 13;i++) {
            S[4] ^= S[0];S[15] ^= S[0];
            arr32_swap(S, St, 0x1E, 15);
            fugue_smix(S, 0, 1, 2, 3);
            S[4] ^= S[0];S[16] ^= S[0];
            arr32_swap(S, St, 0x1E, 14);
            fugue_smix(S, 0, 1, 2, 3);
        }
        S[4] ^= S[0];S[15] ^= S[0];
        h.d[0] = SWAPBE32(S[ 1]);
        h.d[1] = SWAPBE32(S[ 2]);
        h.d[2] = SWAPBE32(S[ 3]);
        h.d[3] = SWAPBE32(S[ 4]);
        h.d[4] = SWAPBE32(S[15]);
        h.d[5] = SWAPBE32(S[16]);
        h.d[6] = SWAPBE32(S[17]);
        if (bits >= 256) h.d[7] = SWAPBE32(S[18]);
        break;
    case 384:
        arr32_swap(S, St, 0x24, 9 * rshift);
        for (int i=0;i < 18;i++) {
            arr32_swap(S, St, 0x24, 3);
            fugue_cmix(S, 0x24);
            fugue_smix(S, 0, 1, 2, 3);
        }
        for (int i=0;i < 13;i++) {
            S[ 4] ^= S[0];
            S[12] ^= S[0];
            S[24] ^= S[0];
            arr32_swap(S, St, 0x24, 12);
            fugue_smix(S, 0, 1, 2, 3);
            S[ 4] ^= S[0];
            S[13] ^= S[0];
            S[24] ^= S[0];
            arr32_swap(S, St, 0x24, 12);
            fugue_smix(S, 0, 1, 2, 3);
            S[ 4] ^= S[0];
            S[13] ^= S[0];
            S[25] ^= S[0];
            arr32_swap(S, St, 0x24, 11);
            fugue_smix(S, 0, 1, 2, 3);
        }
        S[ 4] ^= S[0];
        S[12] ^= S[0];
        S[24] ^= S[0];
        h.d[ 0] = SWAPBE32(S[ 1]);
        h.d[ 1] = SWAPBE32(S[ 2]);
        h.d[ 2] = SWAPBE32(S[ 3]);
        h.d[ 3] = SWAPBE32(S[ 4]);
        h.d[ 4] = SWAPBE32(S[12]);
        h.d[ 5] = SWAPBE32(S[13]);
        h.d[ 6] = SWAPBE32(S[14]);
        h.d[ 7] = SWAPBE32(S[15]);
        h.d[ 8] = SWAPBE32(S[24]);
        h.d[ 9] = SWAPBE32(S[25]);
        h.d[10] = SWAPBE32(S[26]);
        h.d[11] = SWAPBE32(S[27]);
        break;
    case 512:
        arr32_swap(S, St, 0x24, 12 * rshift);
        for (int i=0;i < 32;i++) {
            arr32_swap(S, St, 0x24, 3);
            fugue_cmix(S, 0x24);
            fugue_smix(S, 0, 1, 2, 3);
        }
        for (int i=0;i < 13;i++) {
            S[ 4] ^= S[0];S[ 9] ^= S[0];
            S[18] ^= S[0];S[27] ^= S[0];
            arr32_swap(S, St, 0x24, 9);
            fugue_smix(S, 0, 1, 2, 3);
            S[ 4] ^= S[0];S[10] ^= S[0];
            S[18] ^= S[0];S[27] ^= S[0];
            arr32_swap(S, St, 0x24, 9);
            fugue_smix(S, 0, 1, 2, 3);
            S[ 4] ^= S[0];S[10] ^= S[0];
            S[19] ^= S[0];S[27] ^= S[0];
            arr32_swap(S, St, 0x24, 9);
            fugue_smix(S, 0, 1, 2, 3);
            S[ 4] ^= S[0];S[10] ^= S[0];
            S[19] ^= S[0];S[28] ^= S[0];
            arr32_swap(S, St, 0x24, 8);
            fugue_smix(S, 0, 1, 2, 3);
        }
        S[ 4] ^= S[0];S[ 9] ^= S[0];
        S[18] ^= S[0];S[27] ^= S[0];
        h.d[ 0] = SWAPBE32(S[ 1]);
        h.d[ 1] = SWAPBE32(S[ 2]);
        h.d[ 2] = SWAPBE32(S[ 3]);
        h.d[ 3] = SWAPBE32(S[ 4]);
        h.d[ 4] = SWAPBE32(S[ 9]);
        h.d[ 5] = SWAPBE32(S[10]);
        h.d[ 6] = SWAPBE32(S[11]);
        h.d[ 7] = SWAPBE32(S[12]);
        h.d[ 8] = SWAPBE32(S[18]);
        h.d[ 9] = SWAPBE32(S[19]);
        h.d[10] = SWAPBE32(S[20]);
        h.d[11] = SWAPBE32(S[21]);
        h.d[12] = SWAPBE32(S[27]);
        h.d[13] = SWAPBE32(S[28]);
        h.d[14] = SWAPBE32(S[29]);
        h.d[15] = SWAPBE32(S[30]);
        break;
    }

    return h;
}

static inline has160_block(hash160_t *restrict H, const u32 buf[16]) {
    PHASH160_ABC(H);
    u32 t;
    u32 W[0x14];
    for (int i=0;i < 0x10;i++) W[i] = SWAPLE32(buf[i]);

    W[16] = W[0 ] ^ W[1 ] ^ W[2 ] ^ W[3 ];
    W[17] = W[4 ] ^ W[5 ] ^ W[6 ] ^ W[7 ];
    W[18] = W[8 ] ^ W[9 ] ^ W[10] ^ W[11];
    W[19] = W[12] ^ W[13] ^ W[14] ^ W[15];
    for (int i=0;i < 20;i++) {
        t = ROT32L(a, HAS160_ROT[i]) + ((b & c) | (~b & d)) + e + W[HAS160_NDX[i]];
        e = d;d = c;
        c = ROT32L(b, 10);
        b = a;a = t;
    }

    W[16] = W[3 ] ^ W[6 ] ^ W[9 ] ^ W[12];
    W[17] = W[2 ] ^ W[5 ] ^ W[8 ] ^ W[15];
    W[18] = W[1 ] ^ W[4 ] ^ W[11] ^ W[14];
    W[19] = W[0 ] ^ W[7 ] ^ W[10] ^ W[13];
    for (int i=0;i < 20;i++) {
        t = ROT32L(a, HAS160_ROT[i]) + (b ^ c ^ d) + e + W[HAS160_NDX[i + 20]] + SHA1_K[0];
        e = d;d = c;
        c = ROT32L(b, 17);
        b = a;a = t;
    }

    W[16] = W[5 ] ^ W[7 ] ^ W[12] ^ W[14];
    W[17] = W[0 ] ^ W[2 ] ^ W[9 ] ^ W[11];
    W[18] = W[4 ] ^ W[6 ] ^ W[13] ^ W[15];
    W[19] = W[1 ] ^ W[3 ] ^ W[8 ] ^ W[10];
    for (int i=0;i < 20;i++) {
        t = ROT32L(a, HAS160_ROT[i]) + (c ^ (b | ~d)) + e + W[HAS160_NDX[i + 40]] + SHA1_K[1];
        e = d;d = c;
        c = ROT32L(b, 25);
        b = a;a = t;
    }

    W[16] = W[2 ] ^ W[7 ] ^ W[8 ] ^ W[13];
    W[17] = W[3 ] ^ W[4 ] ^ W[9 ] ^ W[14];
    W[18] = W[0 ] ^ W[5 ] ^ W[10] ^ W[15];
    W[19] = W[1 ] ^ W[6 ] ^ W[11] ^ W[12];
    for (int i=0;i < 20;i++) {
        t = ROT32L(a, HAS160_ROT[i]) + (b ^ c ^ d) + e + W[HAS160_NDX[i + 60]] + SHA1_K[2];
        e = d;d = c;
        c = ROT32L(b, 30);
        b = a;a = t;
    }

    H->d[0] += a;
    H->d[1] += b;
    H->d[2] += c;
    H->d[3] += d;
    H->d[4] += e;
}
EXPORT hash160_t hash_has160(const u8 *restrict src, const size_t size) {
    hash160_t H;
    memcpy(H.d, SHA1_H0, 0x14);
    u32 tbuf[0x10];

    size_t p = 0;
    for (;p + 0x40 <= size;p+=0x40) {
        memcpy(tbuf, src + p, 0x40);
        has160_block(&H, tbuf);
    }

    u32 c = size - p;
    u8 buf[0x40] = {0};
    memcpy(buf, src + p, c);
    md_pad64(buf, c, &H, SWAPLE64(size * 8), has160_block);
    swaple32_arr(H.d, 5);
    return H;
}

static inline u32 haval_ff(u32 a[8], const u32 w, const u32 c, const u32 r, const u32 y) {
    u32 x[7];
    u32 of;
    if (y < 3) of = y * 3 + r - 3;
    else if (y == 3) of = 9 + r - 4;
    else if (y == 4) of = 11 + r - 5;

    arr32_map8i(a + 1, x, 7, HAVAL_PHI + of*7);
    #define X(i) x[6 - (i)]

    u32 t;
    switch (y) {
    case 0: t = X(1) & (X(0) ^  X(4)) ^ X(2) &  X(5)  ^ X(3) & X(6)  ^ X(0);break;
    case 1: t = X(2) & (X(1) & ~X(3)  ^ X(4) &  X(5)  ^ X(6) ^ X(0)) ^ X(4)  & (X(1) ^  X(5)) ^ X(3) & X(5) ^ X(0);break;
    case 2: t = X(3) & (X(1) &  X(2)  ^ X(6) ^  X(0)) ^ X(1) & X(4)  ^ X(2)  &  X(5) ^  X(0);break;
    case 3: t = X(4) & (X(5) & ~X(2)  ^ X(3) & ~X(6)  ^ X(1) ^ X(6)  ^ X(0)) ^  X(3) & (X(1)  & X(2) ^ X(5) ^ X(6)) ^ X(2) & X(6) ^ X(0);break;
    case 4: t = X(0) & (X(1) &  X(2)  & X(3) ^ ~X(5)) ^ X(1) & X(4)  ^ X(2)  &  X(5) ^  X(3)  & X(6);break;
    }
    #undef X

    return ROT32R(t, 7) + ROT32R(a[0],11) + w + c;
}
static inline void haval_block(hash256_t *restrict H, const u32 buf[32], const u8 rounds) {
    u32 X[0x20];
    for (int i=0;i < 0x20;i++) X[i] = SWAPLE32(buf[i]);
    u32 t[8];
    memcpy(t, H->d, 0x20);

    if (rounds > 0) {
        #define T(i) t[7 - ((i) % 8)]
        for (int ix=0;ix < 32;ix++) {
            u32 tarr[8] = {T(ix + 0), T(ix + 1), T(ix + 2), T(ix + 3),
                                T(ix + 4), T(ix + 5), T(ix + 6), T(ix + 7)};
            T(ix) = haval_ff(tarr, X[ix], 0, rounds, 0);
        }
        for (int ri=0;ri < rounds - 1;ri++) {
            for (int ix=0;ix < 32;ix++) {
                u32 tarr[8] = {T(ix + 0), T(ix + 1), T(ix + 2), T(ix + 3),
                                    T(ix + 4), T(ix + 5), T(ix + 6), T(ix + 7)};
                T(ix) = haval_ff(tarr, X[HAVAL_XI[ix + 0x20 * ri]], HAVAL_C[ix + 0x20 * ri], rounds, ri + 1);
            }
        }
        #undef T
    }

    H->d[0] += t[0];
    H->d[1] += t[1];
    H->d[2] += t[2];
    H->d[3] += t[3];
    H->d[4] += t[4];
    H->d[5] += t[5];
    H->d[6] += t[6];
    H->d[7] += t[7];
}
EXPORT hash256_t hash_haval(const u8 *restrict src, const size_t size,
                            const u16 bits, const u8 rounds, const u8 version) {
    hash256_t H;
    memcpy(H.d, HAVAL_H0, 0x20);
    u32 tbuf[0x20];
    size_t p = 0;
    for (;p + 0x80 <= size;p+=0x80) {
        memcpy(tbuf, src + p, 0x80);
        haval_block(&H, tbuf, rounds);
    }

    u8 buf[0x80] = {0};
    u8 c = size - p;
    memcpy(buf, src + p, c);
    buf[c++] = 1;
    if (c > 0x76) c = 0;
    if (c == 0) {
        memcpy(tbuf, buf, 0x80);
        haval_block(&H, tbuf, rounds);
    }
    for (int i=c;i < 0x76;i++) buf[i] = 0;
    c = 0x76;
    buf[c++] = ((bits & 3) << 6) | ((rounds & 7) << 3) | (version & 7);
    buf[c++] = bits >> 2;
    memcpy(tbuf, buf, 0x80);
    const u64 bil = SWAPLE64((u64)size * 8);
    memcpy(tbuf + 0x1E, &bil, 8);
    haval_block(&H, tbuf, rounds);

    u32 t;
    switch (bits) {
    case 128:
        t = (H.d[7] & 0x000000FF) | (H.d[6] & 0xFF000000) | (H.d[5] & 0x00FF0000) | (H.d[4] & 0x0000FF00);
        H.d[0] += ROT32R(t, 8);
        t = (H.d[7] & 0x0000FF00) | (H.d[6] & 0x000000FF) | (H.d[5] & 0xFF000000) | (H.d[4] & 0x00FF0000);
        H.d[1] += ROT32R(t, 16);
        t = (H.d[7] & 0x00FF0000) | (H.d[6] & 0x0000FF00) | (H.d[5] & 0x000000FF) | (H.d[4] & 0xFF000000);
        H.d[2] += ROT32R(t, 24);
        t = (H.d[7] & 0xFF000000) | (H.d[6] & 0x00FF0000) | (H.d[5] & 0x0000FF00) | (H.d[4] & 0x000000FF);
        H.d[3] += t;
        break;
    case 160:
        t = (H.d[7] & 0x0000003F) | (H.d[6] & 0xFE000000) | (H.d[5] & 0x01F80000);
        H.d[0] += ROT32R(t, 19);
        t = (H.d[7] & 0x00000FC0) | (H.d[6] & 0x0000003F) | (H.d[5] & 0xFE000000);
        H.d[1] += ROT32R(t, 25);
        t = (H.d[7] & 0x0007F000) | (H.d[6] & 0x00000FC0) | (H.d[5] & 0x0000003F);
        H.d[2] += t;
        t = (H.d[7] & 0x01F80000) | (H.d[6] & 0x0007F000) | (H.d[5] & 0x00000FC0);
        H.d[3] += t >> 6;
        t = (H.d[7] & 0xFE000000) | (H.d[6] & 0x01F80000) | (H.d[5] & 0x0007F000);
        H.d[4] += t >> 12;
        break;
    case 192:
        t = (H.d[7] & 0x0000001F) | (H.d[6] & 0xBC000000);
        H.d[0] += ROT32R(t, 26);
        t = (H.d[7] & 0x000003E0) | (H.d[6] & 0x0000001F);
        H.d[1] += t;
        t = (H.d[7] & 0x0000FC00) | (H.d[6] & 0x000003E0);
        H.d[2] += t >> 5;
        t = (H.d[7] & 0x001F0000) | (H.d[6] & 0x0000FC00);
        H.d[3] += t >> 10;
        t = (H.d[7] & 0x03E00000) | (H.d[6] & 0x001F0000);
        H.d[4] += t >> 16;
        t = (H.d[7] & 0xFC000000) | (H.d[6] & 0x03E00000);
        H.d[5] += t >> 21;
        break;
    case 224:
        H.d[0] += (H.d[7] >> 27) & 0x1F;
        H.d[1] += (H.d[7] >> 22) & 0x1F;
        H.d[2] += (H.d[7] >> 18) & 0x0F;
        H.d[3] += (H.d[7] >> 13) & 0x1F;
        H.d[4] += (H.d[7] >> 9 ) & 0x0F;
        H.d[5] += (H.d[7] >> 4 ) & 0x1F;
        H.d[6] += H.d[7] & 0x0F;
        break;
    }

    for (int i=0;i < bits / 32;i++) H.d[i] = SWAPLE32(H.d[i]);
    return H;
}

static inline u16 panama_block(u32 *restrict S, u32 *restrict buf, u16 bufp, const u32 *restrict data) {
    u16 p1 = (bufp - 0x40) & 0xF8;
    u16 p2 = (bufp - 8) & 0xF8;
    for (s8 i=0;i < 8;i++) {
        buf[p1 + i] ^= buf[p2 + (i + 2) % 8];
        buf[p2 + (i + 2) % 8] ^= ((data == 0) ? (S + 1) : data)[(i + 2) % 8];
    }

    u32 St[0x11];
    for (s8 i=0;i < 0x11;i++)
        St[i] = S[i] ^ (S[(i + 1) % 0x11] | ~S[(i + 2) % 0x11]);

    S[0] = St[0];
    S[1] = ROT32L(St[7 ], 1);
    S[2] = ROT32L(St[14], 3);
    S[3] = ROT32L(St[4 ], 6);
    S[4] = ROT32L(St[11],10);
    S[5] = ROT32L(St[1 ],15);
    S[6] = ROT32L(St[8 ],21);
    S[7] = ROT32L(St[15],28);
    S[8] = ROT32L(St[5 ], 4);
    S[9] = ROT32L(St[12],13);
    S[10]= ROT32L(St[2 ],23);
    S[11]= ROT32L(St[9 ], 2);
    S[12]= ROT32L(St[16],14);
    S[13]= ROT32L(St[6 ],27);
    S[14]= ROT32L(St[13], 9);
    S[15]= ROT32L(St[3 ],24);
    S[16]= ROT32L(St[10], 8);

    for (s8 i=0;i < 0x11;i++)
        St[i] = S[i] ^ S[(i + 1) % 0x11] ^ S[(i + 4) % 0x11];

    S[0] = St[0] ^ 1;
    if (data == 0) {
        u16 p3 = (bufp + 0x20) & 0xF8;
        for (s8 i=0;i < 8;i++)
            S[i + 1] = St[i + 1] ^ buf[p3 + i];
    } else {
        for (s8 i=0;i < 8;i++)
            S[i + 1] = St[i + 1] ^ data[i];
    }
    u16 p4 = bufp ^ 0x80;
    for (s8 i=0;i < 8;i++)
        S[i + 9] = St[i + 9] ^ buf[p4 + i];

    return p2;
}
EXPORT hash256_t hash_panama(const u8 *restrict src, const size_t size) {
    u32 S[0x11] = {0};
    u32 buf[0x100] = {0};
    size_t p = 0;
    u16 bufp = 0;
    for (;p + 0x20 <= size;p += 0x20) {
        u32 d[8];
        for (s8 i=0;i < 8;i++) d[i] = read32le(src + p + 4 * i);
        bufp = panama_block(S, buf, bufp, d);
    }

    u8 d[0x20];
    u8 dp = size - p;
    memcpy(d, src + p, dp);
    d[dp++] = 1;
    for (;dp < 0x20;dp++) d[dp] = 0;
    bufp = panama_block(S, buf, bufp, (u32 *)d);
    for (s8 i=0;i < 0x20;i++)
        bufp = panama_block(S, buf, bufp, 0);

    hash256_t H;
    for (s8 i=0;i < 8;i++) H.d[i] = SWAPLE32(S[9 + i]);
    return H;
}

static inline u32 sha256_E0(u32 x) { return ROT32L(x,30) ^ ROT32L(x,19) ^ ROT32L(x,10); }
static inline u32 sha256_E1(u32 x) { return ROT32L(x,26) ^ ROT32L(x,21) ^ ROT32L(x, 7); }
static inline u32 sha256_O0(u32 x) { return ROT32L(x,25) ^ ROT32L(x,14) ^ (x >> 3 ); }
static inline u32 sha256_O1(u32 x) { return ROT32L(x,15) ^ ROT32L(x,13) ^ (x >> 10); }
static inline void sha256_block(hash256_t *restrict S, const u32 *restrict buf) {
    u32 W[0x40];
    memcpy(W, buf, 0x10 * sizeof(u32));
    for (int i=0x10;i < 0x40;i++) W[i] = sha256_O1(W[i-2]) + W[i-7] + sha256_O0(W[i-15]) + W[i-16];
    PHASH256_ABC(S);
    for (int i=0;i < 0x40;i++) {
        u32 t1 = h + sha256_E1(e) + ((e & f) ^ ((~e) & g)) + SHA256_K[i] + W[i];
        u32 t2 = sha256_E0(a) + ((a & b) ^ (a & c) ^ (b & c));
        h = g;g = f;f = e;e = d + t1;
        d = c;c = b;b = a;a = t1 + t2;
    }
    S->d[0] += a;S->d[1] += b;
    S->d[2] += c;S->d[3] += d;
    S->d[4] += e;S->d[5] += f;
    S->d[6] += g;S->d[7] += h;
}
EXPORT hash256_t hash_sha256nso(const u8 *restrict src, const size_t size) {
    hash256_t S;
    memcpy(S.d, SHA256_H0, sizeof(SHA256_H0));
    size_t p = 0;
    for (;p + 0x40 <= size;p += 0x40) {
        u32 buf[0x10];
        for (s8 i=0;i < 0x10;i++) buf[i] = read32be(src + p + 4 * i);
        sha256_block(&S, buf);
    }

    u8 d[0x40] = {0};
    u8 dp = size - p;
    memcpy(d, src + p, dp);
    d[dp++] = 0x80;
    if (dp > 0x38) dp = 0;
    u32 buf[0x10];
    if (dp == 0) {
        for (s8 i=0;i < 0x10;i++) buf[i] = read32be(d + 4 * i);
        sha256_block(&S, buf);
    }
    for (;dp < 0x38;dp++) d[dp] = 0;
    for (s8 i=0;i < 14;i++) buf[i] = read32be(d + 4 * i);
    const u64 bis = size * 8;
    buf[14] = SWAPLE32(bis >> 32);
    buf[15] = SWAPLE32(bis & MASK(32));
    sha256_block(&S, buf);
    swapbe32_arr(S.d, 8);
    return S;
}

static inline void lsh256_step(u32 *restrict cv, u32 *restrict tcv, u32 *restrict msg, u8 ix, u8 a, u8 b) {
    for (u8 c=0;c < 8;c++) {
        u32 vl = cv[c + 0] ^ msg[16 * ix + c + 0];
        u32 vr = cv[c + 8] ^ msg[16 * ix + c + 8];
        vl = ROT32L(vl + vr, a) ^ LSH256_STEP[8 * ix + c];
        vr = ROT32L(vl + vr, b);
        tcv[c + 0] = vl + vr;
        tcv[c + 8] = ROT32L(vr, LSH256_GAM[c]);
    }

    cv[0 ] = tcv[6 ];
    cv[1 ] = tcv[4 ];
    cv[2 ] = tcv[5 ];
    cv[3 ] = tcv[7 ];
    cv[4 ] = tcv[12];
    cv[5 ] = tcv[15];
    cv[6 ] = tcv[14];
    cv[7 ] = tcv[13];
    cv[8 ] = tcv[2 ];
    cv[9 ] = tcv[0 ];
    cv[10] = tcv[1 ];
    cv[11] = tcv[3 ];
    cv[12] = tcv[8 ];
    cv[13] = tcv[11];
    cv[14] = tcv[10];
    cv[15] = tcv[9 ];
}
static inline void lsh256_block(const u8 *restrict buf, u32 *restrict cv, u32 *restrict tcv, u32 *restrict msg) {
    for (u8 i=0;i < 0x20;i++) msg[i] = read32le(buf + i * 4);
    for (u8 i=2;i <= 26;i++) {
        u16 ix = i * 0x10;
        msg[ix +  0] = msg[ix - 16] + msg[ix - 29];
        msg[ix +  1] = msg[ix - 15] + msg[ix - 30];
        msg[ix +  2] = msg[ix - 14] + msg[ix - 32];
        msg[ix +  3] = msg[ix - 13] + msg[ix - 31];
        msg[ix +  4] = msg[ix - 12] + msg[ix - 25];
        msg[ix +  5] = msg[ix - 11] + msg[ix - 28];
        msg[ix +  6] = msg[ix - 10] + msg[ix - 27];
        msg[ix +  7] = msg[ix -  9] + msg[ix - 26];
        msg[ix +  8] = msg[ix -  8] + msg[ix - 21];
        msg[ix +  9] = msg[ix -  7] + msg[ix - 22];
        msg[ix + 10] = msg[ix -  6] + msg[ix - 24];
        msg[ix + 11] = msg[ix -  5] + msg[ix - 23];
        msg[ix + 12] = msg[ix -  4] + msg[ix - 17];
        msg[ix + 13] = msg[ix -  3] + msg[ix - 20];
        msg[ix + 14] = msg[ix -  2] + msg[ix - 19];
        msg[ix + 15] = msg[ix -  1] + msg[ix - 18];
    }

    for (u8 i=0;i < 26;) {
        lsh256_step(cv, tcv, msg, i++, 29, 1);
        lsh256_step(cv, tcv, msg, i++, 5, 17);
    }

    for (u8 i=0;i < 16;i++)
        cv[i] ^= msg[16 * 26 + i];
}
EXPORT hash256_t hash_lsh256(const u8 *restrict src, const size_t size, const u16 bits) {
    u32 cv[0x10];
    if (bits == 224) memcpy(cv, LSH256_224_IV, sizeof(cv));
    else memcpy(cv, LSH256_256_IV, sizeof(cv));
    u32 tcv[0x10] = {0};
    u32 msg[0x10 * 27] = {0};

    size_t p = 0;
    for (;p + 0x80 <= size;p += 0x80)
        lsh256_block(src + p, cv, tcv, msg);

    u8 l[0x80] = {0};
    memcpy(l, src + p, size - p);
    l[size - p] = 0x80;
    lsh256_block(l, cv, tcv, msg);

    hash256_t h;
    for (u8 i=0;i < 8;i++)
        h.d[i] = cv[i] ^ cv[i + 8];
    return h;
}
static inline void lsh512_step(u64 *restrict cv, u64 *restrict tcv, u64 *restrict msg, u8 ix, u8 a, u8 b) {
    for (u8 c=0;c < 8;c++) {
        u64 vl = cv[c + 0] ^ msg[16 * ix + c + 0];
        u64 vr = cv[c + 8] ^ msg[16 * ix + c + 8];
        vl = ROT64L(vl + vr, a) ^ LSH512_STEP[8 * ix + c];
        vr = ROT64L(vl + vr, b);
        tcv[c + 0] = vr + vl;
        tcv[c + 8] = ROT64L(vr, LSH512_GAM[c]);
    }

    cv[0 ] = tcv[6 ];
    cv[1 ] = tcv[4 ];
    cv[2 ] = tcv[5 ];
    cv[3 ] = tcv[7 ];
    cv[4 ] = tcv[12];
    cv[5 ] = tcv[15];
    cv[6 ] = tcv[14];
    cv[7 ] = tcv[13];
    cv[8 ] = tcv[2 ];
    cv[9 ] = tcv[0 ];
    cv[10] = tcv[1 ];
    cv[11] = tcv[3 ];
    cv[12] = tcv[8 ];
    cv[13] = tcv[11];
    cv[14] = tcv[10];
    cv[15] = tcv[9 ];
}
static inline void lsh512_block(const u8 *restrict buf, u64 *restrict cv, u64 *restrict tcv, u64 *restrict msg) {
    for (u8 i=0;i < 0x20;i++) msg[i] = read64le(buf + i * 8);
    for (u8 i=2;i <= 28;i++) {
        u16 ix = i * 0x10;
        msg[ix +  0] = msg[ix - 16] + msg[ix - 29];
        msg[ix +  1] = msg[ix - 15] + msg[ix - 30];
        msg[ix +  2] = msg[ix - 14] + msg[ix - 32];
        msg[ix +  3] = msg[ix - 13] + msg[ix - 31];
        msg[ix +  4] = msg[ix - 12] + msg[ix - 25];
        msg[ix +  5] = msg[ix - 11] + msg[ix - 28];
        msg[ix +  6] = msg[ix - 10] + msg[ix - 27];
        msg[ix +  7] = msg[ix -  9] + msg[ix - 26];
        msg[ix +  8] = msg[ix -  8] + msg[ix - 21];
        msg[ix +  9] = msg[ix -  7] + msg[ix - 22];
        msg[ix + 10] = msg[ix -  6] + msg[ix - 24];
        msg[ix + 11] = msg[ix -  5] + msg[ix - 23];
        msg[ix + 12] = msg[ix -  4] + msg[ix - 17];
        msg[ix + 13] = msg[ix -  3] + msg[ix - 20];
        msg[ix + 14] = msg[ix -  2] + msg[ix - 19];
        msg[ix + 15] = msg[ix -  1] + msg[ix - 18];
    }

    for (u8 i=0;i < 28;) {
        lsh512_step(cv, tcv, msg, i++, 23, 59);
        lsh512_step(cv, tcv, msg, i++, 7, 3);
    }

    for (u8 i=0;i < 16;i++)
        cv[i] ^= msg[16 * 28 + i];
}
EXPORT hash512_t hash_lsh512(const u8 *restrict src, const size_t size, const u16 bits) {
    u64 cv[0x10];
    switch (bits) {
        case 224: memcpy(cv, LSH512_224_IV, sizeof(cv));break;
        case 256: memcpy(cv, LSH512_256_IV, sizeof(cv));break;
        case 384: memcpy(cv, LSH512_384_IV, sizeof(cv));break;
        case 512: memcpy(cv, LSH512_512_IV, sizeof(cv));break;
    }
    u64 tcv[0x10] = {0};
    u64 msg[0x10 * 29] = {0};

    size_t p = 0;
    for (;p + 0x100 <= size;p += 0x100)
        lsh512_block(src + p, cv, tcv, msg);

    u8 l[0x100] = {0};
    memcpy(l, src + p, size - p);
    l[size - p] = 0x80;
    lsh512_block(l, cv, tcv, msg);

    hash512_t h;
    for (u8 i=0;i < 8;i++) {
        h.d[i*2+0] = (cv[i] & MASK(32)) ^ (cv[i + 8] & MASK(32));
        h.d[i*2+1] = (cv[i] >> 32) ^ (cv[i + 8] >> 32);
    }
    return h;
}

static inline void luffa_shuf(u32 *restrict a) {
    u32 t = a[7];
    a[7] = a[6];a[6] = a[5];a[5] = a[4];
    a[4] = a[3] ^ t;
    a[3] = a[2] ^ t;
    a[2] = a[1];
    a[1] = a[0] ^ t;
    a[0] = t;
}
static inline void luffa_bit(u32 *restrict a) {
    u32 t = a[0];
    a[0] |= a[1];
    a[2] ^= a[3];
    a[1] = ~a[1];
    a[0] ^= a[3];
    a[3] &= t;

    a[1] ^= a[3];
    a[3] ^= a[2];
    a[2] &= a[0];
    a[0] = ~a[0];
    a[2] ^= a[1];
    a[1] |= a[3];

    t ^= a[1];
    a[3] ^= a[2];
    a[2] &= a[1];
    a[1] ^= a[0];
    a[0] = t;


    t = a[5];
    a[5] |= a[6];
    a[7] ^= a[4];
    a[6] = ~a[6];
    a[5] ^= a[4];

    a[4] &= t;
    a[6] ^= a[4];
    a[4] ^= a[7];
    a[7] &= a[5];
    a[5] = ~a[5];
    a[7] ^= a[6];
    a[6] |= a[4];

    t ^= a[6];
    a[4] ^= a[7];
    a[7] &= a[6];
    a[6] ^= a[5];
    a[5] = t;
}
static inline void luffa_rots(u32 *restrict a) {
    a[4] ^= a[0];
    a[0] = ROT32L(a[0], 2 ) ^ a[4];
    a[4] = ROT32L(a[4], 14) ^ a[0];
    a[0] = ROT32L(a[0], 10) ^ a[4];
    a[4] = ROT32L(a[4], 1);
}
static inline void luffa_rot(u32 *restrict a, const u8 r) {
    luffa_rots(a + 0);
    luffa_rots(a + 1);
    luffa_rots(a + 2);
    luffa_rots(a + 3);
    a[0] ^= LUFFA_RC[r];
    a[4] ^= LUFFA_RC[r + 8];
}
#define R(n,r) V[n] = ROT32L(V[n], r);
#define R4(n,r) R(n+0,r)R(n+1,r)R(n+2,r)R(n+3,r)
static inline void luffa256_block(u32 *restrict V, const u8 *restrict buf) {
    u32 M[8];
    for (u8 i=0;i < 8;i++) M[i] = read32be(buf + i*4);
    u32 a[8];

    #define A(n) a[n] = V[n + 0] ^ V[n + 8] ^ V[n + 0x10];
    A(0)A(1)A(2)A(3)A(4)A(5)A(6)A(7)
    #undef A

    luffa_shuf(a);
    #define A(x,n) V[x+n] ^= a[n] ^ M[n];
    #define B(n) A(0,n)
    B(0)B(1)B(2)B(3)B(4)B(5)B(6)B(7)
    #undef B

    luffa_shuf(M);
    #define B(n) A(8,n)
    B(0)B(1)B(2)B(3)B(4)B(5)B(6)B(7)
    #undef B

    luffa_shuf(M);
    #define B(n) A(0x10,n)
    B(0)B(1)B(2)B(3)B(4)B(5)B(6)B(7)
    #undef B
    #undef A

    R4(0xC, 1)R4(0x14, 2)
    for (u8 i=0;i < 3;i++) {
        for (u8 r=0;r < 8;r++) {
            luffa_bit(V + i * 8);
            luffa_rot(V + i * 8, r + i * 16);
        }
    }
}
#define X(a,b,n) (a)[n] ^= (b)[n];
#define X8(a,b) X(a,b,0)X(a,b,1)X(a,b,2)X(a,b,3)X(a,b,4)X(a,b,5)X(a,b,6)X(a,b,7)
#define XV(a,n,x) a[n] = V[n+x] ^ V[n+x + 8];
#define XV8(a,x) XV(a,0,x)XV(a,1,x)XV(a,2,x)XV(a,3,x)XV(a,4,x)XV(a,5,x)XV(a,6,x)XV(a,7,x)
static inline void luffa384_block(u32 *restrict V, const u8 *restrict buf) {
    u32 M[8];
    for (u8 i=0;i < 8;i++) M[i] = read32be(buf + i*4);
    u32 a[8];
    u32 b[8];

    XV8(a, 0x00)
    XV8(b, 0x10)
    X8(a, b)
    luffa_shuf(a);
    X8(V + 0x00, a)X8(V + 0x08, a)
    X8(V + 0x10, a)X8(V + 0x18, a)

    u32 t = V[7];
    b[7] = V[6];b[6] = V[5];b[5] = V[4];
    b[4] = V[3] ^ t;
    b[3] = V[2] ^ t;
    b[2] = V[1];
    b[1] = V[0] ^ t;
    b[0] = t;

    X8(b, V + 0x18)
    luffa_shuf(V + 0x18);
    X8(V + 0x18, V + 0x10)
    luffa_shuf(V + 0x10);
    X8(V + 0x10, V + 0x08)
    luffa_shuf(V + 0x08);
    X8(V + 0x08, V + 0x00)

    #define A(n) V[n] = b[n] ^ M[n];
    A(0)A(1)A(2)A(3)A(4)A(5)A(6)A(7)
    #undef A

    luffa_shuf(M);
    X8(V + 8, M)
    luffa_shuf(M);
    X8(V + 0x10, M)
    luffa_shuf(M);
    X8(V + 0x18, M)

    R4(0xC, 1)R4(0x14,2)
    R4(0x1C,3)
    for (u8 i=0;i < 4;i++) {
        for (u8 r=0;r < 8;r++) {
            luffa_bit(V + i * 8);
            luffa_rot(V + i * 8, r + i * 16);
        }
    }
}
static inline void luffa512_block(u32 *restrict V, const u8 *restrict buf) {
    u32 M[8];
    for (u8 i=0;i < 8;i++) M[i] = read32be(buf + i*4);
    u32 a[8];
    u32 b[8];

    XV8(a, 0x00)
    XV8(b, 0x10)
    X8(a, b)
    X8(a, V + 0x20)
    luffa_shuf(a);
    X8(V + 0x00, a)X8(V + 0x08, a)
    X8(V + 0x10, a)X8(V + 0x18, a)
    X8(V + 0x20, a)

    u32 t = V[7];
    b[7] = V[6];b[6] = V[5];b[5] = V[4];
    b[4] = V[3] ^ t;
    b[3] = V[2] ^ t;
    b[2] = V[1];
    b[1] = V[0] ^ t;
    b[0] = t;

    X8(b, V + 8)
    luffa_shuf(V + 0x08);
    X8(V + 0x08, V + 0x10)
    luffa_shuf(V + 0x10);
    X8(V + 0x10, V + 0x18)
    luffa_shuf(V + 0x18);
    X8(V + 0x18, V + 0x20)
    luffa_shuf(V + 0x20);
    X8(V + 0x20, V + 0x00)

    t = b[7];
    V[7] = b[6];V[6] = b[5];V[5] = b[4];
    V[4] = b[3] ^ t;
    V[3] = b[2] ^ t;
    V[2] = b[1];
    V[1] = b[0] ^ t;
    V[0] = t;

    X8(V + 0x00, V + 0x20)
    luffa_shuf(V + 0x20);
    X8(V + 0x20, V + 0x18);
    luffa_shuf(V + 0x18);
    X8(V + 0x18, V + 0x10)
    luffa_shuf(V + 0x10);
    X8(V + 0x10, V + 0x08)
    luffa_shuf(V + 0x08);
    X8(V + 0x08, b)

    X8(V + 0x00, M)
    luffa_shuf(M);
    X8(V + 8, M)
    luffa_shuf(M);
    X8(V + 0x10, M)
    luffa_shuf(M);
    X8(V + 0x18, M)
    luffa_shuf(M);
    X8(V + 0x20, M)

    R4(0xC, 1)R4(0x14,2)
    R4(0x1C,3)R4(0x24,4)
    for (u8 i=0;i < 5;i++) {
        for (u8 r=0;r < 8;r++) {
            luffa_bit(V + i * 8);
            luffa_rot(V + i * 8, r + i * 16);
        }
    }
}
#undef XV8
#undef XV
#undef X8
#undef X
#undef R4
#undef R
EXPORT hash512_t hash_luffa(const u8 *restrict src, const size_t size, const u16 bits) {
    u32 V[0x28];
    void (*luffa_block)(u32 *restrict V, const u8 *restrict buf);
    switch (bits) {
        case 224:
        case 256:
            memcpy(V, LUFFA_IV, 0x18 * 4);
            luffa_block = luffa256_block;
            break;
        case 384:
            memcpy(V, LUFFA_IV, 0x20 * 4);
            luffa_block = luffa384_block;
            break;
        case 512:
            memcpy(V, LUFFA_IV, 0x28 * 4);
            luffa_block = luffa512_block;
            break;
    }
    size_t p = 0;
    for (;p + 0x20 <= size;p += 0x20)
        luffa_block(V, src + p);

    u8 l[0x20] = {0};
    memcpy(l, src + p, size - p);
    l[size - p] = 0x80;
    luffa_block(V, l);
    for (u8 i=0;i <= size - p;i++) l[i] = 0;
    luffa_block(V, l);

    hash512_t h;
    switch (bits) {
        case 224:
        case 256:
            for (u8 i=0;i < (bits >> 5);i++) h.d[i] = SWAPBE32(V[i] ^ V[i + 8] ^ V[i + 16]);
            break;
        case 384:
            for (u8 i=0;i < 8;i++) h.d[i+0] = SWAPBE32(V[i] ^ V[i + 8] ^ V[i + 0x10] ^ V[i + 0x18]);
            luffa_block(V, l);
            for (u8 i=0;i < 4;i++) h.d[i+8] = SWAPBE32(V[i] ^ V[i + 8] ^ V[i + 0x10] ^ V[i + 0x18]);
            break;
        case 512:
            for (u8 i=0;i < 8;i++) h.d[i+0] = SWAPBE32(V[i] ^ V[i + 8] ^ V[i + 0x10] ^ V[i + 0x18] ^ V[i + 0x20]);
            luffa_block(V, l);
            for (u8 i=0;i < 8;i++) h.d[i+8] = SWAPBE32(V[i] ^ V[i + 8] ^ V[i + 0x10] ^ V[i + 0x18] ^ V[i + 0x20]);
            break;
    }
    return h;
}

static inline void cubehash_block(u32 *restrict X) {
    #define AR(a,b,r) X[b] = X[a] + X[b];X[a] = ROT32L(X[a], r);
    #define A7(a,b) AR(a,b,7)
    #define A1(a,b) AR(a,b,11)
    #define XX(a,b) X[a] ^= X[b];
    for (u8 i=0;i < 8;i++) {
        #define A2(a) A7(a,a+0x10)
        A2(0x0)A2(0x1)A2(0x2)A2(0x3)
        A2(0x4)A2(0x5)A2(0x6)A2(0x7)
        A2(0x8)A2(0x9)A2(0xA)A2(0xB)
        A2(0xC)A2(0xD)A2(0xE)A2(0xF)
        #undef A2

        #define X1(a) XX(a,a+8)
        #define X3(a) XX(a,a+0x18)
        X1(0x8)X1(0x9)X1(0xA)X1(0xB)
        X1(0xC)X1(0xD)X1(0xE)X1(0xF)
        X3(0x0)X3(0x1)X3(0x2)X3(0x3)
        X3(0x4)X3(0x5)X3(0x6)X3(0x7)
        #undef X3
        #undef X1

        A1(0x8,0x12)A1(0x9,0x13)
        A1(0xA,0x10)A1(0xB,0x11)
        A1(0xC,0x16)A1(0xD,0x17)
        A1(0xE,0x14)A1(0xF,0x15)
        A1(0x0,0x1A)A1(0x1,0x1B)
        A1(0x2,0x18)A1(0x3,0x19)
        A1(0x4,0x1E)A1(0x5,0x1F)
        A1(0x6,0x1C)A1(0x7,0x1D)

        XX(0xC,0x12)XX(0xD,0x13)
        XX(0xE,0x10)XX(0xF,0x11)
        XX(0x8,0x16)XX(0x9,0x17)
        XX(0xA,0x14)XX(0xB,0x15)
        XX(0x4,0x1A)XX(0x5,0x1B)
        XX(0x6,0x18)XX(0x7,0x19)
        XX(0x0,0x1E)XX(0x1,0x1F)
        XX(0x2,0x1C)XX(0x3,0x1D)

        A7(0xC,0x13)A7(0xD,0x12)
        A7(0xE,0x11)A7(0xF,0x10)
        A7(0x8,0x17)A7(0x9,0x16)
        A7(0xA,0x15)A7(0xB,0x14)
        A7(0x4,0x1B)A7(0x5,0x1A)
        A7(0x6,0x19)A7(0x7,0x18)
        A7(0x0,0x1F)A7(0x1,0x1E)
        A7(0x2,0x1D)A7(0x3,0x1C)
        #undef A7

        XX(0x4,0x13)XX(0x5,0x12)
        XX(0x6,0x11)XX(0x7,0x10)
        XX(0x0,0x17)XX(0x1,0x16)
        XX(0x2,0x15)XX(0x3,0x14)
        XX(0xC,0x1B)XX(0xD,0x1A)
        XX(0xE,0x19)XX(0xF,0x18)
        XX(0x8,0x1F)XX(0x9,0x1E)
        XX(0xA,0x1D)XX(0xB,0x1C)

        A1(0x4,0x11)A1(0x5,0x10)
        A1(0x6,0x13)A1(0x7,0x12)
        A1(0x0,0x15)A1(0x1,0x14)
        A1(0x2,0x17)A1(0x3,0x16)
        A1(0xC,0x19)A1(0xD,0x18)
        A1(0xE,0x1B)A1(0xF,0x1A)
        A1(0x8,0x1D)A1(0x9,0x1C)
        A1(0xA,0x1F)A1(0xB,0x1E)
        #undef A1
        #undef AR

        XX(0x0,0x11)XX(0x1,0x10)
        XX(0x2,0x13)XX(0x3,0x12)
        XX(0x4,0x15)XX(0x5,0x14)
        XX(0x6,0x17)XX(0x7,0x16)
        XX(0x8,0x19)XX(0x9,0x18)
        XX(0xA,0x1B)XX(0xB,0x1A)
        XX(0xC,0x1D)XX(0xD,0x1C)
        XX(0xE,0x1F)XX(0xF,0x1E)
        #undef XX
    }
}
static inline void cubehash_read(u32 *restrict X, const u8 *restrict buf) {
    for (u8 i=0;i < 8;i++) X[i] ^= read32le(buf + i * 4);
}
EXPORT hash512_t hash_cubehash(const u8 *restrict src, const size_t size, const u16 bits) {
    u32 X[0x20];
    #define I(b) case b: memcpy(X, CUBEHASH ## b ## _IV, sizeof(X));break;
    switch (bits) {
        I(224)
        I(256)
        I(384)
        I(512)
    }
    #undef I

    size_t p = 0;
    for (;p + 0x20 <= size;p += 0x20) {
        cubehash_read(X, src + p);
        cubehash_block(X);
    }

    u8 l[0x20] = {0};
    memcpy(l, src + p, size - p);
    l[size - p] = 0x80;
    cubehash_read(X, l);
    cubehash_block(X);
    X[0x1F] ^= 1;
    for (u8 i=0;i < 10;i++) cubehash_block(X);

    hash512_t h;
    for (u8 i=0;i < (bits >> 5);i++) h.d[i] = SWAPLE32(X[i]);
    return h;
}

static inline void shavite256_block(u32 *restrict H, u32 *restrict RK, const u8 *restrict buf, const u64 c) {
    u8 u = 0;
    for (;u < 0x10;u++)
        RK[u] = read32le(buf + u * 4);

    for (u8 r=0;r < 4;r++) {
        for (u8 i=0;i < 2;i++) {
            u32 t0,t1,t2,t3;
            aes_tbox(RK[u - 15], RK[u - 14], RK[u - 13], RK[u - 16],
                     &t0, &t1, &t2, &t3);
            RK[u + 0] = t0 ^ RK[u - 4];
            RK[u + 1] = t1 ^ RK[u - 3];
            RK[u + 2] = t2 ^ RK[u - 2];
            RK[u + 3] = t3 ^ RK[u - 1];
            if (u == 16) {
                RK[16] ^= c & MASK(32);
                RK[17] ^= ~(c >> 32);
            } else if (u == 56) {
                RK[57] ^= c >> 32;
                RK[58] ^= ~(c & MASK(32));
            }
            u += 4;

            aes_tbox(RK[u - 15], RK[u - 14], RK[u - 13], RK[u - 16],
                     &t0, &t1, &t2, &t3);
            RK[u + 0] = t0 ^ RK[u - 4];
            RK[u + 1] = t1 ^ RK[u - 3];
            RK[u + 2] = t2 ^ RK[u - 2];
            RK[u + 3] = t3 ^ RK[u - 1];
            if (u == 84) {
                RK[86] ^= c >> 32;
                RK[87] ^= ~(c & MASK(32));
            } else if (u == 124) {
                RK[124] ^= c & MASK(32);
                RK[127] ^= ~(c >> 32);
            }
            u += 4;
        }
        for (u8 i=0;i < 4;i++) {
            RK[u + 0] = RK[u - 16] ^ RK[u - 3];
            RK[u + 1] = RK[u - 15] ^ RK[u - 2];
            RK[u + 2] = RK[u - 14] ^ RK[u - 1];
            RK[u + 3] = RK[u - 13] ^ RK[u - 0];
            u += 4;
        }
    }

    u32 P[8];
    memcpy(P, H, sizeof(P));
    u = 0;
    for (u8 r=0;r < 6;r++) {
        u32 t0,t1,t2,t3;
        aes_tbox(RK[u+0] ^ P[4], RK[u+1] ^ P[5],
                 RK[u+2] ^ P[6], RK[u+3] ^ P[7],
                 &t0, &t1, &t2, &t3);
        u += 4;
        u32 t4,t5,t6,t7;
        aes_tbox(RK[u+0] ^ t0, RK[u+1] ^ t1,
                 RK[u+2] ^ t2, RK[u+3] ^ t3,
                 &t4, &t5, &t6, &t7);
        u += 4;
        aes_tbox(RK[u+0] ^ t4, RK[u+1] ^ t5,
                 RK[u+2] ^ t6, RK[u+3] ^ t7,
                 &t0, &t1, &t2, &t3);
        u += 4;
        P[0] ^= t0;P[1] ^= t1;
        P[2] ^= t2;P[3] ^= t3;

        aes_tbox(RK[u+0] ^ P[0], RK[u+1] ^ P[1],
                 RK[u+2] ^ P[2], RK[u+3] ^ P[3],
                 &t0, &t1, &t2, &t3);
        u += 4;
        aes_tbox(RK[u+0] ^ t0, RK[u+1] ^ t1,
                 RK[u+2] ^ t2, RK[u+3] ^ t3,
                 &t4, &t5, &t6, &t7);
        u += 4;
        aes_tbox(RK[u+0] ^ t4, RK[u+1] ^ t5,
                 RK[u+2] ^ t6, RK[u+3] ^ t7,
                 &t0, &t1, &t2, &t3);
        u += 4;
        P[4] ^= t0;P[5] ^= t1;
        P[6] ^= t2;P[7] ^= t3;
    }
    for (u8 i=0;i < 8;i++) H[i] ^= P[i];
}
EXPORT hash256_t hash_shavite256(const u8 *restrict src, const size_t size, const u16 bits) {
    u32 H[8];
    u32 RK[0x90] = {0};
    #define I(b) case b: memcpy(H, SHAVITE ## b ## _IV, sizeof(H));break;
    switch (bits) {
        I(224)
        I(256)
    }
    #undef I

    size_t p = 0;
    for (;p + 0x40 <= size;p += 0x40)
        shavite256_block(H, RK, src + p, (p + 0x40) << 3);

    u8 l[0x40] = {0};
    const u8 rem = size - p;
    memcpy(l, src + p, rem);
    u64 c = (u64)size << 3;
    l[rem] = 0x80;
    if (rem == 0) {
        l[0] = 0x80;
        c = 0;
    } else if (rem >= 54) {
        shavite256_block(H, RK, l, c);
        for (u8 i=0;i < 54;i++) l[i] = 0;
        c = 0;
    }
    write64le((u64)size << 3, l + 54);
    write16le(bits, l + 0x3E);
    shavite256_block(H, RK, l, c);

    hash256_t h;
    for (u8 i=0;i < (bits >> 5);i++) h.d[i] = SWAPLE32(H[i]);
    return h;
}
static inline void shavite512_block(u32 *restrict H, u32 *restrict RK, const u8 *restrict buf, const uint128_t c) {
    u16 u = 0;
    for (;u < 0x20;u++)
        RK[u] = read32le(buf + u * 4);

    for (;;) {
        for (u8 i=0;i < 4;i++) {
            u32 t0,t1,t2,t3;
            aes_tbox(RK[u - 31], RK[u - 30], RK[u - 29], RK[u - 32],
                     &t0, &t1, &t2, &t3);
            RK[u + 0] = t0 ^ RK[u - 4];
            RK[u + 1] = t1 ^ RK[u - 3];
            RK[u + 2] = t2 ^ RK[u - 2];
            RK[u + 3] = t3 ^ RK[u - 1];
            if (u == 32) {
                RK[32] ^= uint128_32(c, 0);
                RK[33] ^= uint128_32(c, 1);
                RK[34] ^= uint128_32(c, 2);
                RK[35] ^= ~uint128_32(c, 3);
            } else if (u == 0x1B8) {
                RK[0x1B8] ^= uint128_32(c, 1);
                RK[0x1B9] ^= uint128_32(c, 0);
                RK[0x1BA] ^= uint128_32(c, 3);
                RK[0x1BB] ^= ~uint128_32(c, 2);
            }
            u += 4;

            aes_tbox(RK[u - 31], RK[u - 30], RK[u - 29], RK[u - 32],
                     &t0, &t1, &t2, &t3);
            RK[u + 0] = t0 ^ RK[u - 4];
            RK[u + 1] = t1 ^ RK[u - 3];
            RK[u + 2] = t2 ^ RK[u - 2];
            RK[u + 3] = t3 ^ RK[u - 1];
            if (u == 0xA4) {
                RK[0xA4] ^= uint128_32(c, 3);
                RK[0xA5] ^= uint128_32(c, 2);
                RK[0xA6] ^= uint128_32(c, 1);
                RK[0xA7] ^= ~uint128_32(c, 0);
            } else if (u == 0x13C) {
                RK[0x13C] ^= uint128_32(c, 2);
                RK[0x13D] ^= uint128_32(c, 3);
                RK[0x13E] ^= uint128_32(c, 0);
                RK[0x13F] ^= ~uint128_32(c, 1);
            }
            u += 4;
        }
        if (u == 0x1C0) break;
        for (u8 i=0;i < 8;i++) {
            RK[u + 0] = RK[u - 32] ^ RK[u - 7];
            RK[u + 1] = RK[u - 31] ^ RK[u - 6];
            RK[u + 2] = RK[u - 30] ^ RK[u - 5];
            RK[u + 3] = RK[u - 29] ^ RK[u - 4];
            u += 4;
        }
    }

    u32 P[0x10];
    memcpy(P, H, sizeof(P));
    u = 0;
    for (u8 r=0;r < 14;r++) {
        u32 t0,t1,t2,t3;
        aes_tbox(RK[u+0] ^ P[4], RK[u+1] ^ P[5],
                 RK[u+2] ^ P[6], RK[u+3] ^ P[7],
                 &t0, &t1, &t2, &t3);
        u += 4;
        u32 t4,t5,t6,t7;
        aes_tbox(RK[u+0] ^ t0, RK[u+1] ^ t1,
                 RK[u+2] ^ t2, RK[u+3] ^ t3,
                 &t4, &t5, &t6, &t7);
        u += 4;
        aes_tbox(RK[u+0] ^ t4, RK[u+1] ^ t5,
                 RK[u+2] ^ t6, RK[u+3] ^ t7,
                 &t0, &t1, &t2, &t3);
        u += 4;
        aes_tbox(RK[u+0] ^ t0, RK[u+1] ^ t1,
                 RK[u+2] ^ t2, RK[u+3] ^ t3,
                 &t4, &t5, &t6, &t7);
        u += 4;
        P[0] ^= t4;P[1] ^= t5;
        P[2] ^= t6;P[3] ^= t7;

        aes_tbox(RK[u+0] ^ P[12], RK[u+1] ^ P[13],
                 RK[u+2] ^ P[14], RK[u+3] ^ P[15],
                 &t0, &t1, &t2, &t3);
        u += 4;
        aes_tbox(RK[u+0] ^ t0, RK[u+1] ^ t1,
                 RK[u+2] ^ t2, RK[u+3] ^ t3,
                 &t4, &t5, &t6, &t7);
        u += 4;
        aes_tbox(RK[u+0] ^ t4, RK[u+1] ^ t5,
                 RK[u+2] ^ t6, RK[u+3] ^ t7,
                 &t0, &t1, &t2, &t3);
        u += 4;
        aes_tbox(RK[u+0] ^ t0, RK[u+1] ^ t1,
                 RK[u+2] ^ t2, RK[u+3] ^ t3,
                 &t4, &t5, &t6, &t7);
        u += 4;
        P[8 ] ^= t4;P[9 ] ^= t5;
        P[10] ^= t6;P[11] ^= t7;

        #define S(i) t0=P[i];P[i]=P[i-4];P[i-4]=P[i-8];P[i-8]=P[i-12];P[i-12]=t0;
        S(0xC)S(0xD)S(0xE)S(0xF)
        #undef S
    }
    for (u8 i=0;i < 16;i++) H[i] ^= P[i];
}
EXPORT hash512_t hash_shavite512(const u8 *restrict src, const size_t size, const u16 bits) {
    u32 H[0x10];
    u32 RK[0x1C0] = {0};
    #define I(b) case b: memcpy(H, SHAVITE ## b ## _IV, sizeof(H));break;
    switch (bits) {
        I(384)
        I(512)
    }
    #undef I

    size_t p = 0;
    uint128_t pc = uint128(0,0);
    for (;p + 0x80 <= size;p += 0x80) {
        uint128_addp(&pc, 0x80 << 3);
        shavite512_block(H, RK, src + p, pc);
    }

    u8 l[0x80] = {0};
    const u8 rem = size - p;
    memcpy(l, src + p, rem);
    uint128_addp(&pc, rem << 3);
    const uint128_t oc = uint128_cpy(pc);
    l[rem] = 0x80;
    if (rem == 0) {
        l[0] = 0x80;
        pc = uint128(0,0);
    } else if (rem >= 0x6E) {
        shavite512_block(H, RK, l, pc);
        for (u8 i=0;i < 0x6E;i++) l[i] = 0;
        pc = uint128(0,0);
    }
    write64le(oc.l, l + 0x6E);
    write64le(oc.h, l + 0x76);
    write16le(bits, l + 0x7E);
    shavite512_block(H, RK, l, pc);

    hash512_t h;
    for (u8 i=0;i < (bits >> 5);i++) h.d[i] = SWAPLE32(H[i]);
    return h;
}

static inline void simd256_round(u32 *restrict S, const u32 *restrict W, const u8 is, const u8 r0, const u8 r1, const u8 r2, const u8 r3) {
    u32 T[8];
    #define X(i,w,r,p) S[i] = ROT32L(S[12 + i] + W[w] + (((S[4 + i] ^ S[8 + i]) & S[i]) ^ S[8 + i]),r)\
        + T[SIMD256_PPK[is + p] ^ i];S[12 + i] = S[8 + i];S[8 + i] = S[4 + i];S[4 + i] = T[i];
    #define RX(i,r,rn) T[0] = ROT32L(S[0],r);T[1] = ROT32L(S[1],r);T[2] = ROT32L(S[2],r);T[3] = ROT32L(S[3],r);\
        X(0,i*4,rn,i)X(1,i*4+1,rn,i)X(2,i*4+2,rn,i)X(3,i*4+3,rn,i)
    RX(0,r0,r1)RX(1,r1,r2)RX(2,r2,r3)RX(3,r3,r0)
    #undef X
    #define X(i,w,r,p) S[i] = ROT32L(S[12 + i] + W[w] + ((S[0 + i] & S[4 + i]) | ((S[0 + i] | S[4 + i]) & S[8 + i])),r)\
        + T[SIMD256_PPK[is + p] ^ i];S[12 + i] = S[8 + i];S[8 + i] = S[4 + i];S[4 + i] = T[i];
    RX(4,r0,r1)RX(5,r1,r2)RX(6,r2,r3)RX(7,r3,r0)
    #undef X
    #undef RX
}
static inline void simd512_round(u32 *restrict S, const u32 *restrict W, const u8 is, const u8 r0, const u8 r1, const u8 r2, const u8 r3) {
    u32 T[8];
    #define X(i,w,r,p) S[i] = ROT32L(S[24 + i] + W[w] + (((S[8 + i] ^ S[16 + i]) & S[i]) ^ S[16 + i]),r)\
        + T[SIMD512_PPK[is + p] ^ i];S[24 + i] = S[16 + i];S[16 + i] = S[8 + i];S[8 + i] = T[i];
    #define RX(i,r,rn) T[0] = ROT32L(S[0],r);T[1] = ROT32L(S[1],r);T[2] = ROT32L(S[2],r);T[3] = ROT32L(S[3],r);\
        T[4] = ROT32L(S[4],r);T[5] = ROT32L(S[5],r);T[6] = ROT32L(S[6],r);T[7] = ROT32L(S[7],r);\
        X(0,i*8+0,rn,i)X(1,i*8+1,rn,i)X(2,i*8+2,rn,i)X(3,i*8+3,rn,i)\
        X(4,i*8+4,rn,i)X(5,i*8+5,rn,i)X(6,i*8+6,rn,i)X(7,i*8+7,rn,i)
    RX(0,r0,r1)RX(1,r1,r2)RX(2,r2,r3)RX(3,r3,r0)
    #undef X
    #define X(i,w,r,p) S[i] = ROT32L(S[24 + i] + W[w] + ((S[0 + i] & S[8 + i]) | ((S[0 + i] | S[8 + i]) & S[16 + i])),r)\
        + T[SIMD512_PPK[is + p] ^ i];S[24 + i] = S[16 + i];S[16 + i] = S[8 + i];S[8 + i] = T[i];
    RX(4,r0,r1)RX(5,r1,r2)RX(6,r2,r3)RX(7,r3,r0)
    #undef X
    #undef RX
}
#define A(i,x,p,p2) m = Q[p2 + u + i];n = Q[p2 + u + i + p];\
    t = ((n * SIMD_ALPHA[v + i * x]) & 0xFFFF) + ((s32)(n * SIMD_ALPHA[v + i * x]) >> 16);\
    Q[p2 + u + i] = m + t;Q[p2 + u + p + i] = m - t;
#define AL(a1,a2,a3,l,p) for (u16 u=0,v=0;u < l;u += 4,v += p) {\
    u32 t;\
    if (u != 0) { A(0,a1,a2,a3) }\
    A(1,a1,a2,a3)A(2,a1,a2,a3)A(3,a1,a2,a3)\
}
#define SW(b,a) m = Q[b];n = Q[b+a];Q[b] = m + n;Q[b+a] = m - n;
static inline void simd256_fft(const u8 *restrict b, const u8 x, u32 *restrict Q) {
    static const u8 xs = 1 << 2;
    static const u8 xd = 4 << 1; // xs << 1
    #define S(i,s) {\
    u32 x0 = b[x + s + (i+0) * xd];u32 x1 = b[x + s + (i+2) * xd];\
    u32 x2 = b[x + s + (i+4) * xd];u32 x3 = b[x + s + (i+6) * xd];\
    u32 a0 = x0 + x2;u32 a1 = x0 + (x2 << 4);\
    u32 a2 = x0 - x2;u32 a3 = x0 - (x2 << 4);\
    u32 b0 = x1 + x3;\
    u32 b1 = (((x1 << 2) + (x3 << 6)) & 0xFF) - (((x1 << 2) + (x3 << 6)) >> 8);\
    u32 b2 = (x1 << 4) - (x3 << 4);\
    u32 b3 = (((x1 << 6) + (x3 << 2)) & 0xFF) - (((x1 << 6) + (x3 << 2)) >> 8);\
    D[i*8+0] = a0 + b0;D[i*8+1] = a1 + b1;D[i*8+2] = a2 + b2;D[i*8+3] = a3 + b3;\
    D[i*8+4] = a0 - b0;D[i*8+5] = a1 - b1;D[i*8+6] = a2 - b2;D[i*8+7] = a3 - b3;\
    }
    #define S2(o,s) {\
    u32 D[0x10];\
    S(0,s)S(1,s)\
    Q[o*16+0 ] = D[0] + (D[8 ] << 0);Q[o*16+1 ] = D[1] + (D[9 ] << 1);\
    Q[o*16+2 ] = D[2] + (D[10] << 2);Q[o*16+3 ] = D[3] + (D[11] << 3);\
    Q[o*16+4 ] = D[4] + (D[12] << 4);Q[o*16+5 ] = D[5] + (D[13] << 5);\
    Q[o*16+6 ] = D[6] + (D[14] << 6);Q[o*16+7 ] = D[7] + (D[15] << 7);\
    Q[o*16+8 ] = D[0] - (D[8 ] << 0);Q[o*16+9 ] = D[1] - (D[9 ] << 1);\
    Q[o*16+10] = D[2] - (D[10] << 2);Q[o*16+11] = D[3] - (D[11] << 3);\
    Q[o*16+12] = D[4] - (D[12] << 4);Q[o*16+13] = D[5] - (D[13] << 5);\
    Q[o*16+14] = D[6] - (D[14] << 6);Q[o*16+15] = D[7] - (D[15] << 7);\
    }

    S2(0,0)
    S2(1,xs)
    #undef S2
    #undef S

    u32 m,n;
    SW(0,16)
    AL(8,16,0, 16,32)
}
static inline void simd256_block(u32 *restrict S, const u8 *restrict buf, const s8 last) {
    u32 Q[0x80];
    simd256_fft(buf, 0, Q);
    simd256_fft(buf, 2, Q + 32);
    u32 m,n;
    SW(0,32)
    AL(4,32,0, 32,16)

    simd256_fft(buf, 1, Q + 64);
    simd256_fft(buf, 3, Q + 96);
    SW(64,32)
    AL(4,32,64, 32,16)

    SW(0,64)
    AL(2,64,0, 64,8)
    for (u8 i=0;i < 0x80;i++) {
        s32 t = Q[i] + (last ? SIMD256_YOFFF : SIMD256_YOFFN)[i];
        t = (t & 0xFFFF) + (t >> 16);
        t = (t & 0xFF) - (t >> 8);
        t = (t & 0xFF) - (t >> 8);
        Q[i] = t <= 0x80 ? t : t - 0x101;
    }

    u32 TS[0x10];
    memcpy(TS, S, sizeof(TS));
    for (u8 i=0;i < 0x10;i++) S[i] ^= read32le(buf + i * 4);

    u32 W[0x20];
    #define M(i,a1,a2,m) W[u + i] = ((Q[v + 2 * i + a1] * m) & 0xFFFF) + ((Q[v + 2 * i + a2] * m) << 16);
    #define M4(o,a1,a2,m) for (u8 u=0;u < 32;u += 4) {\
        u32 v = SIMD256_W[(u >> 2) + o];\
        M(0,a1,a2,m)M(1,a1,a2,m)M(2,a1,a2,m)M(3,a1,a2,m)\
    }
    M4(0,0,1,185)
    simd256_round(S,W, 0,3,23,17,27);
    M4(8,0,1,185)
    simd256_round(S,W, 2,28,19,22,7);
    M4(16,-128,-64,233)
    simd256_round(S,W, 1,29,9,15,5);
    M4(24,-191,-127,233)
    simd256_round(S,W, 0,4,13,10,25);
    #undef M4
    #undef M

    #define X(i,ti,r,t) S[i] = ROT32L(S[12 + i] + TS[ti] + (((S[4 + i] ^ S[8 + i]) & S[i]) ^ S[8 + i]),r) + T[t];\
        S[12 + i] = S[8 + i];S[8 + i] = S[4 + i];S[4 + i] = T[i];
    #define RX(i,r1,r2,t0,t1,t2,t3) {u32 T[4];\
        T[0] = ROT32L(S[0],r1);T[1] = ROT32L(S[1],r1);T[2] = ROT32L(S[2],r1);T[3] = ROT32L(S[3],r1);\
        X(0,i*4,r2,t0)X(1,i*4+1,r2,t1)X(2,i*4+2,r2,t2)X(3,i*4+3,r2,t3)\
    }
    RX(0,4 ,13,3,2,1,0)
    RX(1,13,10,1,0,3,2)
    RX(2,10,25,2,3,0,1)
    RX(3,25,4 ,3,2,1,0)
    #undef RX
    #undef X
}
static inline void simd512_fft(const u8 *restrict b, const u8 x, u32 *restrict Q) {
    static const u8 xs = 1 << 2;
    static const u8 xd = 4 << 1; // xs << 1
    #define S(d,i,s) {\
    u32 x0 = b[x + s + (i+0) * xd];u32 x1 = b[x + s + (i+4) * xd];\
    u32 x2 = b[x + s + (i+8) * xd];u32 x3 = b[x + s + (i+12) * xd];\
    u32 a0 = x0 + x2;u32 a1 = x0 + (x2 << 4);\
    u32 a2 = x0 - x2;u32 a3 = x0 - (x2 << 4);\
    u32 b0 = x1 + x3;\
    u32 b1 = (((x1 << 2) + (x3 << 6)) & 0xFF) - (((x1 << 2) + (x3 << 6)) >> 8);\
    u32 b2 = (x1 << 4) - (x3 << 4);\
    u32 b3 = (((x1 << 6) + (x3 << 2)) & 0xFF) - (((x1 << 6) + (x3 << 2)) >> 8);\
    D[d*8+0] = a0 + b0;D[d*8+1] = a1 + b1;D[d*8+2] = a2 + b2;D[d*8+3] = a3 + b3;\
    D[d*8+4] = a0 - b0;D[d*8+5] = a1 - b1;D[d*8+6] = a2 - b2;D[d*8+7] = a3 - b3;\
    }
    #define S2(o,s,i) {\
    u32 D[0x10];\
    S(0,0 + i,s)S(1,2 + i,s)\
    Q[o*16+0 ] = D[0] + (D[8 ] << 0);Q[o*16+1 ] = D[1] + (D[9 ] << 1);\
    Q[o*16+2 ] = D[2] + (D[10] << 2);Q[o*16+3 ] = D[3] + (D[11] << 3);\
    Q[o*16+4 ] = D[4] + (D[12] << 4);Q[o*16+5 ] = D[5] + (D[13] << 5);\
    Q[o*16+6 ] = D[6] + (D[14] << 6);Q[o*16+7 ] = D[7] + (D[15] << 7);\
    Q[o*16+8 ] = D[0] - (D[8 ] << 0);Q[o*16+9 ] = D[1] - (D[9 ] << 1);\
    Q[o*16+10] = D[2] - (D[10] << 2);Q[o*16+11] = D[3] - (D[11] << 3);\
    Q[o*16+12] = D[4] - (D[12] << 4);Q[o*16+13] = D[5] - (D[13] << 5);\
    Q[o*16+14] = D[6] - (D[14] << 6);Q[o*16+15] = D[7] - (D[15] << 7);\
    }

    S2(0,0,0)
    S2(1,0,1)
    u32 m,n;
    SW(0,16)
    AL(8,16,0, 16,32)

    S2(2,xs,0)
    S2(3,xs,1)
    #undef S2
    #undef S

    SW(32,16)
    AL(8,16,32, 16,32)
    SW(0,32)
    AL(4,32,0, 32,16)
}
static inline void simd512_block(u32 *restrict S, const u8 *restrict buf, const s8 last) {
    u32 Q[0x100];
    simd512_fft(buf, 0, Q);
    simd512_fft(buf, 2, Q + 64);
    u32 m,n;
    SW(0,64)
    AL(2,64,0, 64,8)

    simd512_fft(buf, 1, Q + 128);
    simd512_fft(buf, 3, Q + 192);
    SW(128,64)
    AL(2,64,128, 64,8)

    SW(0,128)
    AL(1,128,0, 128,4)
    for (u16 i=0;i < 0x100;i++) {
        s32 t = Q[i] + (last ? SIMD512_YOFFF : SIMD512_YOFFN)[i];
        t = (t & 0xFFFF) + (t >> 16);
        t = (t & 0xFF) - (t >> 8);
        t = (t & 0xFF) - (t >> 8);
        Q[i] = t <= 0x80 ? t : t - 0x101;
    }

    u32 TS[0x20];
    memcpy(TS, S, sizeof(TS));
    for (u8 i=0;i < 0x20;i++) S[i] ^= read32le(buf + i * 4);

    u32 W[0x40];
    #define M(i,a1,a2,m) W[u + i] = ((Q[v + 2 * i + a1] * m) & 0xFFFF) + ((Q[v + 2 * i + a2] * m) << 16);
    #define M8(o,a1,a2,m) for (u8 u=0;u < 64;u += 8) {\
        u32 v = SIMD512_W[(u >> 3) + o];\
        M(0,a1,a2,m)M(1,a1,a2,m)M(2,a1,a2,m)M(3,a1,a2,m)\
        M(4,a1,a2,m)M(5,a1,a2,m)M(6,a1,a2,m)M(7,a1,a2,m)\
    }
    M8(0,0,1,185)
    simd512_round(S,W, 0,3,23,17,27);
    M8(8,0,1,185)
    simd512_round(S,W, 1,28,19,22,7);
    M8(16,-256,-128,233)
    simd512_round(S,W, 2,29,9,15,5);
    M8(24,-383,-255,233)
    simd512_round(S,W, 3,4,13,10,25);
    #undef M8
    #undef M

    #define X(i,ti,r,t) S[i] = ROT32L(S[24 + i] + TS[ti] + (((S[8 + i] ^ S[16 + i]) & S[i]) ^ S[16 + i]),r) + T[t];\
        S[24 + i] = S[16 + i];S[16 + i] = S[8 + i];S[8 + i] = T[i];
    #define RX(i,r1,r2,t0,t1,t2,t3,t4,t5,t6,t7) {u32 T[8];\
        T[0] = ROT32L(S[0],r1);T[1] = ROT32L(S[1],r1);T[2] = ROT32L(S[2],r1);T[3] = ROT32L(S[3],r1);\
        T[4] = ROT32L(S[4],r1);T[5] = ROT32L(S[5],r1);T[6] = ROT32L(S[6],r1);T[7] = ROT32L(S[7],r1);\
        X(0,i*8+0,r2,t0)X(1,i*8+1,r2,t1)X(2,i*8+2,r2,t2)X(3,i*8+3,r2,t3)\
        X(4,i*8+4,r2,t4)X(5,i*8+5,r2,t5)X(6,i*8+6,r2,t6)X(7,i*8+7,r2,t7)\
    }
    RX(0,4 ,13, 5,4,7,6,1,0,3,2)
    RX(1,13,10, 7,6,5,4,3,2,1,0)
    RX(2,10,25, 4,5,6,7,0,1,2,3)
    RX(3,25,4 , 1,0,3,2,5,4,7,6)
    #undef RX
    #undef X
}
#undef SW
#undef AL
#undef A
#define I(b) case b: memcpy(S, SIMD ## b ## _IV, sizeof(S));break;
EXPORT hash256_t hash_simd256(const u8 *restrict src, const size_t size, const u16 bits) {
    u32 S[0x10];
    switch (bits) {
        I(224)
        I(256)
    }

    size_t p = 0;
    for (;p + 0x40 <= size;p += 0x40)
        simd256_block(S, src + p, 0);

    u8 l[0x40] = {0};
    if (p < size) {
        memcpy(l, src + p, size - p);
        simd256_block(S, l, 0);
        for (u8 i=8;i < size - p;i++) l[i] = 0;
    }
    write64le((u64)size << 3, l);
    simd256_block(S, l, 1);

    hash256_t h;
    for (u8 i=0;i < (bits >> 5);i++) h.d[i] = SWAPLE32(S[i]);
    return h;
}
EXPORT hash512_t hash_simd512(const u8 *restrict src, const size_t size, const u16 bits) {
    u32 S[0x20];
    switch (bits) {
        I(384)
        I(512)
    }

    size_t p = 0;
    for (;p + 0x80 <= size;p += 0x80)
        simd512_block(S, src + p, 0);

    u8 l[0x80] = {0};
    if (p < size) {
        memcpy(l, src + p, size - p);
        simd512_block(S, l, 0);
        for (u8 i=8;i < size - p;i++) l[i] = 0;
    }
    write64le((u64)size << 3, l);
    simd512_block(S, l, 1);

    hash512_t h;
    for (u8 i=0;i < (bits >> 5);i++) h.d[i] = SWAPLE32(S[i]);
    return h;
}
#undef I

#define XN(i) T[i] = A[i] ^ (A[(i+1) % 0x13] | ~A[(i+2) % 0x13]);
#define XR(a,t,r) A[a] = ROT32L(T[t],r);
#define XRF A[0] = T[0];\
    XR(1 ,7 ,31)XR(2 ,14,29)XR(3 ,2 ,26)\
    XR(4 ,9 ,22)XR(5 ,16,17)XR(6 ,4 ,11)\
    XR(7 ,11,4 )XR(8 ,18,28)XR(9 ,6 ,19)\
    XR(10,13,9 )XR(11,1 ,30)XR(12,8 ,18)\
    XR(13,15,5 )XR(14,3 ,23)XR(15,10,8 )\
    XR(16,17,24)XR(17,5 ,7 )XR(18,12,21)
#define XX(i) T[i] = A[i] ^ A[(i+1) % 0x13] ^ A[(i+4) % 0x13];
#define M XN(0 )XN(1 )XN(2 )\
    XN(3 )XN(4 )XN(5 )XN(6 )XN(7 )XN(8 )XN(9 )XN(10)\
    XN(11)XN(12)XN(13)XN(14)XN(15)XN(16)XN(17)XN(18)\
    XRF\
    XX(0 )XX(1 )XX(2 )XX(3 )XX(4 )XX(5 )XX(6 )XX(7 )\
    XX(8 )XX(9 )XX(10)XX(11)XX(12)XX(13)XX(14)XX(15)\
    XX(16)XX(17)XX(18)\
    A[0] = T[0] ^ 1;memcpy(A + 1, T + 1, sizeof(T) - 4);
static inline void radiogatun32_block(u32 *restrict A, u32 *restrict B, const u8 *restrict buf) {
    size_t p = 0;
    for (s8 m=12;m >= 0;m--) {
        u32 p0 = read32le(buf + p);p += 4;
        u32 p1 = read32le(buf + p);p += 4;
        u32 p2 = read32le(buf + p);p += 4;
        u8 bj = (m == 12) ? 0 : 3 * (m + 1);
        B[bj + 0] ^= p0;B[bj + 1] ^= p1;B[bj + 2] ^= p2;
        A[16] ^= p0;A[17] ^= p1;A[18] ^= p2;

        bj = m * 3;
        #define X(b,a) if ((bj += 3) == 39) bj = 0;\
            B[bj + b] ^= A[a];
        #define X4(a) X(0,a*3+1)X(1,a*3+2)X(2,a*3+3)
        X4(0)X4(1)X4(2)X4(3)
        #undef X4
        #undef X

        u32 T[0x13];
        M

        bj = m * 3;
        A[13] ^= B[bj + 0];A[14] ^= B[bj + 1];A[15] ^= B[bj + 2];
    }
}
EXPORT hash256_t hash_radiogatun32(const u8 *restrict src, const size_t size) {
    u32 A[0x13] = {0};
    u32 B[0x27] = {0};
    size_t p = 0;
    for (;p + 0x9C <= size;p += 0x9C) radiogatun32_block(A, B, src + p);

    u8 l[0x9C] = {0};
    const u8 rem = size - p;
    memcpy(l, src + p, rem);
    l[rem] = 1;
    radiogatun32_block(A, B, l);

    hash256_t h;
    u8 hp = 0;
    u8 num = 20 - (0x9B - rem) / 12;
    while (num-- > 0) {
        #define X(b,a) B[b] ^= A[a];
        X(0 ,1 )X(4 ,2 )X(8 ,3 )X(9 ,4 )
        X(13,5 )X(17,6 )X(18,7 )X(22,8 )
        X(26,9 )X(27,10)X(31,11)X(35,12)
        #undef X

        u32 T[0x13];
        M

        memcpy(T, B + 36, 3 * 4);
        A[13] ^= T[0];A[14] ^= T[1];A[15] ^= T[2];
        memmove(B + 3, B, 36 * 4);
        memcpy(B, T, 3 * 4);
        if (num < 4) {
            h.d[hp++] = SWAPLE32(A[1]);
            h.d[hp++] = SWAPLE32(A[2]);
        }
    }
    return h;
}
#undef XR
#undef XRF
#define XR(a,t,r) A[a] = ROT64L(T[t],r);
#define XRF A[0] = T[0];\
    XR(1 ,7 ,63)XR(2 ,14,61)XR(3 ,2 ,58)\
    XR(4 ,9 ,54)XR(5 ,16,49)XR(6 ,4 ,43)\
    XR(7 ,11,36)XR(8 ,18,28)XR(9 ,6 ,19)\
    XR(10,13,9 )XR(11,1 ,62)XR(12,8 ,50)\
    XR(13,15,37)XR(14,3 ,23)XR(15,10,8 )\
    XR(16,17,56)XR(17,5 ,39)XR(18,12,21)
static inline void radiogatun64_block(u64 *restrict A, u64 *restrict B, const u8 *restrict buf) {
    size_t p = 0;
    for (s8 m=12;m >= 0;m--) {
        u64 p0 = read64le(buf + p);p += 8;
        u64 p1 = read64le(buf + p);p += 8;
        u64 p2 = read64le(buf + p);p += 8;
        u8 bj = (m == 12) ? 0 : 3 * (m + 1);
        B[bj + 0] ^= p0;B[bj + 1] ^= p1;B[bj + 2] ^= p2;
        A[16] ^= p0;A[17] ^= p1;A[18] ^= p2;

        bj = m * 3;
        #define X(b,a) if ((bj += 3) == 39) bj = 0;\
            B[bj + b] ^= A[a];
        #define X4(a) X(0,a*3+1)X(1,a*3+2)X(2,a*3+3)
        X4(0)X4(1)X4(2)X4(3)
        #undef X4
        #undef X

        u64 T[0x13];
        M

        bj = m * 3;
        A[13] ^= B[bj + 0];A[14] ^= B[bj + 1];A[15] ^= B[bj + 2];
    }
}
EXPORT hash256_t hash_radiogatun64(const u8 *restrict src, const size_t size) {
    u64 A[0x13] = {0};
    u64 B[0x27] = {0};
    size_t p = 0;
    for (;p + 0x138 <= size;p += 0x138) radiogatun64_block(A, B, src + p);

    u8 l[0x138] = {0};
    const u8 rem = size - p;
    memcpy(l, src + p, rem);
    l[rem] = 1;
    radiogatun64_block(A, B, l);

    hash256_t h;
    u8 hp = 0;
    u8 num = 18 - (0x137 - rem) / 24;
    while (num-- > 0) {
        #define X(b,a) B[b] ^= A[a];
        X(0 ,1 )X(4 ,2 )X(8 ,3 )X(9 ,4 )
        X(13,5 )X(17,6 )X(18,7 )X(22,8 )
        X(26,9 )X(27,10)X(31,11)X(35,12)
        #undef X

        u64 T[0x13];
        M

        memcpy(T, B + 36, 3 * 8);
        A[13] ^= T[0];A[14] ^= T[1];A[15] ^= T[2];
        memmove(B + 3, B, 36 * 8);
        memcpy(B, T, 3 * 8);
        if (num < 2) {
            h.d[hp++] = SWAPLE32(A[1] & MASK(32));
            h.d[hp++] = SWAPLE32(A[1] >> 32);
            h.d[hp++] = SWAPLE32(A[2] & MASK(32));
            h.d[hp++] = SWAPLE32(A[2] >> 32);
        }
    }
    return h;
}
#undef M
#undef XX
#undef XRF
#undef XR
#undef XN

static inline void jh_SL(u64 *restrict H, const u8 r) {
    u64 c,t,x0,x1,x2,x3;
    #define X(i) c = JH_C[(r << 2) + i];x0=H[i];x1=H[4+i];x2=H[8+i];x3=H[12+i];\
        x3 = ~x3;x0 ^= c & ~x2;t = c ^ (x0 & x1);x0 ^= x2 & x3;\
        x3 ^= ~x1 & x2;x1 ^= x0 & x2;x2 ^= x0 & ~x3;x0 ^= x1 | x3;\
        x3 ^= x1 & x2;x1 ^= t & x0;x2 ^= t;\
        H[i]=x0;H[4+i]=x1;H[8+i]=x2;H[12+i]=x3;
    X(0)X(1)X(2)X(3)
    #undef X

    #define X(i) H[2+i] ^= H[4+i];H[6+i] ^= H[8+i];\
        H[10+i] ^= H[12+i] ^ H[i];H[14+i] ^= H[i];\
        H[i] ^= H[6+i];H[4+i] ^= H[10+i];\
        H[8+i] ^= H[14+i] ^ H[2+i];H[12+i] ^= H[2+i];
    X(0)X(1)
    #undef X
}
static inline void jh_W(u64 *restrict H, const u64 c, const u8 n) {
    #define X(i) H[i] = ((H[i] & c) << n) | ((H[i] >> n) & c);
    X(2 )X(3 )X(6 )X(7 )
    X(10)X(11)X(14)X(15)
    #undef X
}
static inline void jh_block(u64 *restrict H, const u8 *restrict buf) {
    u64 M[8];
    for (u8 i=0;i < 8;i++) M[i] = read64be(buf + i * 8);
    for (u8 i=0;i < 8;i++) H[i] ^= M[i];

    #define X(i,c) jh_SL(H, r + i);jh_W(H, c, 1 << i);
    #define S(i) t = H[i];H[i]=H[i+1];H[i+1] = t;
    for (u8 r=0;r < 42;r += 7) {
        X(0,0x5555555555555555)
        X(1,0x3333333333333333)
        X(2,0x0F0F0F0F0F0F0F0F)
        X(3,0x00FF00FF00FF00FF)
        X(4,0x0000FFFF0000FFFF)
        X(5,0x00000000FFFFFFFF)
        jh_SL(H, r + 6);
        u64 t;
        S(2)S(6)S(10)S(14)
    }
    #undef S
    #undef X

    for (u8 i=0;i < 8;i++) H[8+i] ^= M[i];
}
EXPORT hash512_t hash_jh(const u8 *restrict src, const size_t size, const u16 bits) {
    u64 H[0x10];
    #define I(b) case b: memcpy(H, JH ## b ## _IV, sizeof(H));break;
    switch (bits) {
        I(224)
        I(256)
        I(384)
        I(512)
    }
    #undef I

    size_t p = 0;
    for (;p + 0x40 <= size;p += 0x40)
        jh_block(H, src + p);

    u8 l[0x40] = {0};
    u8 rem = size - p;
    l[rem] = 0x80;
    if (rem > 0) {
        memcpy(l, src + p, rem);
        jh_block(H, l);
        for (u8 i=0;i <= rem;i++) l[i] = 0;
    }
    write64be(size >> 61, l + 48);
    write64be((u64)size << 3, l + 56);
    jh_block(H, l);

    u32 t[16];
    for (u8 i=0;i < 8;i++) {
        t[i*2+0] = SWAPBE32(H[i + 8] >> 32);
        t[i*2+1] = SWAPBE32(H[i + 8] & MASK(32));
    }
    hash512_t h;
    memcpy(h.d, t + (16 - (bits >> 5)), bits >> 3);
    return h;
}

EXPORT void derive_protectit2(u8 *restrict buf) {
    for (s8 i=0;i < 16;i+=2) {
        buf[i+0] = ((buf[i+0] ^ 0xA5) & 0x3F) << 2;
        buf[i+1] = ((buf[i+1] ^ 0x5A) & 0x3F) << 2;
    }
    u8 tmp[0x10];
    memcpy(tmp, buf, 4);
    memcpy(tmp + 4, buf + 12,4);
    memcpy(tmp + 8, buf + 8, 4);
    memcpy(tmp + 12,buf + 4, 4);
    memcpy(buf, tmp, 0x10);
}

#ifdef __cplusplus
}
#endif
