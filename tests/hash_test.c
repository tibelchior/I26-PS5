/* Computer check of ps5/ps5_hash.c: prints digests that tests/hash_check.py compares with Python's. */
#include <stdint.h>
#include <stdio.h>
const void *CryptoNative_EvpMd5(void), *CryptoNative_EvpSha1(void), *CryptoNative_EvpSha256(void),
    *CryptoNative_EvpSha384(void), *CryptoNative_EvpSha512(void);
void *CryptoNative_EvpMdCtxCreate(const void *);
int32_t CryptoNative_EvpDigestUpdate(void *, const void *, int32_t);
int32_t CryptoNative_EvpDigestFinalEx(void *, uint8_t *, uint32_t *);
int32_t CryptoNative_EvpDigestOneShot(const void *, const void *, int32_t, uint8_t *, uint32_t *);
int main(void) {
    static uint8_t data[100000];
    for (int i = 0; i < 100000; ++i) data[i] = (uint8_t)(i * 31 + (i >> 8));
    const void *kinds[] = {CryptoNative_EvpMd5(), CryptoNative_EvpSha1(), CryptoNative_EvpSha256(),
                           CryptoNative_EvpSha384(), CryptoNative_EvpSha512()};
    for (int k = 0; k < 5; ++k)
        for (int n = 0; n <= 301; ++n) {
            const int size = n == 301 ? 100000 : n;
            uint8_t one[64], parts[64];
            uint32_t length, again;
            CryptoNative_EvpDigestOneShot(kinds[k], data, size, one, &length);
            void *c = CryptoNative_EvpMdCtxCreate(kinds[k]);
            for (int at = 0, step = 1; at < size; at += step, step = step * 3 % 197 + 1)
                CryptoNative_EvpDigestUpdate(c, data + at, at + step > size ? size - at : step);
            CryptoNative_EvpDigestFinalEx(c, parts, &again);
            for (int pass = 0; pass < 2; ++pass) {
                printf("%d %d ", k, size);
                for (uint32_t i = 0; i < length; ++i) printf("%02x", (pass ? parts : one)[i]);
                printf("\n");
            }
        }
    return 0;
}
