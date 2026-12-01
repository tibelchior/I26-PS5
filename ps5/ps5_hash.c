/* MD5, SHA-1 and SHA-2 behind the names .NET's OpenSSL layer calls (OpenSSL is not built for the title). The game
 * hashes map files, palettes and its mesh cache. SHA-3 reports itself as not available. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int id, size, block; /* digest and block bytes */
} md;

enum { MD5, SHA1, SHA256, SHA384, SHA512 };
static const md kinds[] = {{MD5, 16, 64}, {SHA1, 20, 64}, {SHA256, 32, 64}, {SHA384, 48, 128}, {SHA512, 64, 128}};

typedef struct {
    const md *kind;
    uint64_t h[8], bytes;
    uint8_t buffer[128];
    unsigned used;
} context;

static uint32_t rol(uint32_t x, int n) { return x << n | x >> (32 - n); }
static uint32_t ror(uint32_t x, int n) { return x >> n | x << (32 - n); }
static uint64_t ror64(uint64_t x, int n) { return x >> n | x << (64 - n); }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t be64(const uint8_t *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }

static const uint32_t md5_k[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};

static void md5_block(uint64_t *h, const uint8_t *p) {
    static const uint8_t turn[16] = {7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21};
    uint32_t w[16], a = h[0], b = h[1], c = h[2], d = h[3];
    memcpy(w, p, 64); /* little endian, as the console is */
    for (int i = 0; i < 64; ++i) {
        uint32_t f;
        int g;
        if (i < 16) f = (b & c) | (~b & d), g = i;
        else if (i < 32) f = (d & b) | (~d & c), g = (5 * i + 1) & 15;
        else if (i < 48) f = b ^ c ^ d, g = (3 * i + 5) & 15;
        else f = c ^ (b | ~d), g = (7 * i) & 15;
        const uint32_t next = b + rol(a + f + md5_k[i] + w[g], turn[(i >> 4) * 4 + (i & 3)]);
        a = d, d = c, c = b, b = next;
    }
    h[0] = (uint32_t)(h[0] + a), h[1] = (uint32_t)(h[1] + b), h[2] = (uint32_t)(h[2] + c), h[3] = (uint32_t)(h[3] + d);
}

static void sha1_block(uint64_t *h, const uint8_t *p) {
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; ++i) w[i] = be32(p + 4 * i);
    for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; ++i) {
        uint32_t f, k;
        if (i < 20) f = (b & c) | (~b & d), k = 0x5a827999;
        else if (i < 40) f = b ^ c ^ d, k = 0x6ed9eba1;
        else if (i < 60) f = (b & c) | (b & d) | (c & d), k = 0x8f1bbcdc;
        else f = b ^ c ^ d, k = 0xca62c1d6;
        const uint32_t next = rol(a, 5) + f + e + k + w[i];
        e = d, d = c, c = rol(b, 30), b = a, a = next;
    }
    const uint32_t add[5] = {a, b, c, d, e};
    for (int i = 0; i < 5; ++i) h[i] = (uint32_t)(h[i] + add[i]);
}

static const uint64_t sha_k[80] = { /* the upper halves of the first 64 are SHA-256's */
    0x428a2f98d728ae22, 0x7137449123ef65cd, 0xb5c0fbcfec4d3b2f, 0xe9b5dba58189dbbc, 0x3956c25bf348b538,
    0x59f111f1b605d019, 0x923f82a4af194f9b, 0xab1c5ed5da6d8118, 0xd807aa98a3030242, 0x12835b0145706fbe,
    0x243185be4ee4b28c, 0x550c7dc3d5ffb4e2, 0x72be5d74f27b896f, 0x80deb1fe3b1696b1, 0x9bdc06a725c71235,
    0xc19bf174cf692694, 0xe49b69c19ef14ad2, 0xefbe4786384f25e3, 0x0fc19dc68b8cd5b5, 0x240ca1cc77ac9c65,
    0x2de92c6f592b0275, 0x4a7484aa6ea6e483, 0x5cb0a9dcbd41fbd4, 0x76f988da831153b5, 0x983e5152ee66dfab,
    0xa831c66d2db43210, 0xb00327c898fb213f, 0xbf597fc7beef0ee4, 0xc6e00bf33da88fc2, 0xd5a79147930aa725,
    0x06ca6351e003826f, 0x142929670a0e6e70, 0x27b70a8546d22ffc, 0x2e1b21385c26c926, 0x4d2c6dfc5ac42aed,
    0x53380d139d95b3df, 0x650a73548baf63de, 0x766a0abb3c77b2a8, 0x81c2c92e47edaee6, 0x92722c851482353b,
    0xa2bfe8a14cf10364, 0xa81a664bbc423001, 0xc24b8b70d0f89791, 0xc76c51a30654be30, 0xd192e819d6ef5218,
    0xd69906245565a910, 0xf40e35855771202a, 0x106aa07032bbd1b8, 0x19a4c116b8d2d0c8, 0x1e376c085141ab53,
    0x2748774cdf8eeb99, 0x34b0bcb5e19b48a8, 0x391c0cb3c5c95a63, 0x4ed8aa4ae3418acb, 0x5b9cca4f7763e373,
    0x682e6ff3d6b2b8a3, 0x748f82ee5defb2fc, 0x78a5636f43172f60, 0x84c87814a1f0ab72, 0x8cc702081a6439ec,
    0x90befffa23631e28, 0xa4506cebde82bde9, 0xbef9a3f7b2c67915, 0xc67178f2e372532b, 0xca273eceea26619c,
    0xd186b8c721c0c207, 0xeada7dd6cde0eb1e, 0xf57d4f7fee6ed178, 0x06f067aa72176fba, 0x0a637dc5a2c898a6,
    0x113f9804bef90dae, 0x1b710b35131c471b, 0x28db77f523047d84, 0x32caab7b40c72493, 0x3c9ebe0a15c9bebc,
    0x431d67c49c100d4c, 0x4cc5d4becb3e42b6, 0x597f299cfc657e2a, 0x5fcb6fab3ad6faec, 0x6c44198c4a475817};

static void sha256_block(uint64_t *h, const uint8_t *p) {
    uint32_t w[64], s[8];
    for (int i = 0; i < 8; ++i) s[i] = h[i];
    for (int i = 0; i < 16; ++i) w[i] = be32(p + 4 * i);
    for (int i = 16; i < 64; ++i)
        w[i] = w[i - 16] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] +
               (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10));
    for (int i = 0; i < 64; ++i) {
        const uint32_t e = s[4], a = s[0];
        const uint32_t t1 = s[7] + (ror(e, 6) ^ ror(e, 11) ^ ror(e, 25)) + ((e & s[5]) ^ (~e & s[6])) +
                            (uint32_t)(sha_k[i] >> 32) + w[i];
        const uint32_t t2 = (ror(a, 2) ^ ror(a, 13) ^ ror(a, 22)) + ((a & s[1]) ^ (a & s[2]) ^ (s[1] & s[2]));
        memmove(s + 1, s, 7 * sizeof *s);
        s[4] += t1, s[0] = t1 + t2;
    }
    for (int i = 0; i < 8; ++i) h[i] = (uint32_t)(h[i] + s[i]);
}

static void sha512_block(uint64_t *h, const uint8_t *p) {
    uint64_t w[80], s[8];
    for (int i = 0; i < 8; ++i) s[i] = h[i];
    for (int i = 0; i < 16; ++i) w[i] = be64(p + 8 * i);
    for (int i = 16; i < 80; ++i)
        w[i] = w[i - 16] + (ror64(w[i - 15], 1) ^ ror64(w[i - 15], 8) ^ (w[i - 15] >> 7)) + w[i - 7] +
               (ror64(w[i - 2], 19) ^ ror64(w[i - 2], 61) ^ (w[i - 2] >> 6));
    for (int i = 0; i < 80; ++i) {
        const uint64_t e = s[4], a = s[0];
        const uint64_t t1 = s[7] + (ror64(e, 14) ^ ror64(e, 18) ^ ror64(e, 41)) + ((e & s[5]) ^ (~e & s[6])) +
                            sha_k[i] + w[i];
        const uint64_t t2 = (ror64(a, 28) ^ ror64(a, 34) ^ ror64(a, 39)) + ((a & s[1]) ^ (a & s[2]) ^ (s[1] & s[2]));
        memmove(s + 1, s, 7 * sizeof *s);
        s[4] += t1, s[0] = t1 + t2;
    }
    for (int i = 0; i < 8; ++i) h[i] += s[i];
}

static void start(context *c, const md *kind) {
    static const uint64_t first[5][8] = {
        {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476},
        {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0},
        {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19},
        {0xcbbb9d5dc1059ed8, 0x629a292a367cd507, 0x9159015a3070dd17, 0x152fecd8f70e5939, 0x67332667ffc00b31,
         0x8eb44a8768581511, 0xdb0c2e0d64f98fa7, 0x47b5481dbefa4fa4},
        {0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1, 0x510e527fade682d1,
         0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179}};
    c->kind = kind;
    memcpy(c->h, first[kind->id], sizeof c->h);
    c->bytes = 0, c->used = 0;
}

static void block(context *c, const uint8_t *p) {
    static void (*const run[])(uint64_t *, const uint8_t *) = {md5_block, sha1_block, sha256_block, sha512_block,
                                                              sha512_block};
    run[c->kind->id](c->h, p);
}

static void update(context *c, const uint8_t *p, size_t n) {
    const unsigned size = c->kind->block;
    c->bytes += n;
    if (c->used) {
        const size_t take = n < size - c->used ? n : size - c->used;
        memcpy(c->buffer + c->used, p, take);
        c->used += take, p += take, n -= take;
        if (c->used < size) return;
        block(c, c->buffer);
        c->used = 0;
    }
    for (; n >= size; p += size, n -= size) block(c, p);
    if (n) memcpy(c->buffer, p, n);
    c->used = n;
}

static void finish(context *c, uint8_t *out) {
    const unsigned size = c->kind->block, length = size == 64 ? 8 : 16;
    const uint64_t bits = c->bytes * 8;
    uint8_t pad[256] = {0x80};
    const unsigned zeros = (c->used + 1 + length <= size ? size : 2 * size) - c->used - length;
    for (int i = 0; i < 8; ++i) /* the length: little endian for MD5, big endian for SHA */
        pad[zeros + length - 8 + i] = (uint8_t)(bits >> 8 * (c->kind->id == MD5 ? i : 7 - i));
    update(c, pad, zeros + length);
    const int word = c->kind->id >= SHA384 ? 8 : 4;
    for (int i = 0; i < c->kind->size; ++i) {
        const int at = i % word;
        out[i] = (uint8_t)(c->h[i / word] >> 8 * (c->kind->id == MD5 ? at : word - 1 - at));
    }
}

/* ---- the names System.Security.Cryptography imports: 1 is success, but 0 for the initialisation ---- */

int32_t CryptoNative_EnsureOpenSslInitialized(void) { return 0; }
void CryptoNative_ErrClearError(void) {}
uint64_t CryptoNative_ErrGetExceptionError(int32_t *allocation_failed) {
    if (allocation_failed) *allocation_failed = 0;
    return 0;
}
void CryptoNative_ErrErrorStringN(uint64_t error, char *out, int32_t size) {
    (void)error;
    if (out && size > 0) *out = 0;
}

const md *CryptoNative_EvpMd5(void) { return &kinds[MD5]; }
const md *CryptoNative_EvpSha1(void) { return &kinds[SHA1]; }
const md *CryptoNative_EvpSha256(void) { return &kinds[SHA256]; }
const md *CryptoNative_EvpSha384(void) { return &kinds[SHA384]; }
const md *CryptoNative_EvpSha512(void) { return &kinds[SHA512]; }
const md *CryptoNative_EvpSha3_256(void) { return NULL; }
const md *CryptoNative_EvpSha3_384(void) { return NULL; }
const md *CryptoNative_EvpSha3_512(void) { return NULL; }
const md *CryptoNative_EvpShake128(void) { return NULL; }
const md *CryptoNative_EvpShake256(void) { return NULL; }
int32_t CryptoNative_EvpMdSize(const md *kind) { return kind->size; }
int32_t CryptoNative_GetMaxMdSize(void) { return 64; }

context *CryptoNative_EvpMdCtxCreate(const md *kind) {
    context *c = kind ? malloc(sizeof *c) : NULL;
    if (c) start(c, kind);
    return c;
}
void CryptoNative_EvpMdCtxDestroy(context *c) { free(c); }
int32_t CryptoNative_EvpDigestReset(context *c, const md *kind) {
    start(c, kind);
    return 1;
}
int32_t CryptoNative_EvpDigestUpdate(context *c, const void *data, int32_t size) {
    if (size > 0) update(c, data, (size_t)size);
    return 1;
}
int32_t CryptoNative_EvpDigestFinalEx(context *c, uint8_t *out, uint32_t *size) {
    *size = c->kind->size;
    finish(c, out);
    return 1;
}
int32_t CryptoNative_EvpDigestCurrent(const context *c, uint8_t *out, uint32_t *size) {
    context copy = *c;
    return CryptoNative_EvpDigestFinalEx(&copy, out, size);
}
int32_t CryptoNative_EvpDigestOneShot(const md *kind, const void *data, int32_t size, uint8_t *out, uint32_t *out_size) {
    if (!kind) return 0;
    context c;
    start(&c, kind);
    CryptoNative_EvpDigestUpdate(&c, data, size);
    return CryptoNative_EvpDigestFinalEx(&c, out, out_size);
}
