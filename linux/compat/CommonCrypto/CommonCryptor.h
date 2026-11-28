// Apple's <CommonCrypto/CommonCryptor.h> for Linux: AES as the library uses it (linux/compat.c). One call for whole
// blocks in ECB (the profiles), and a cryptor for CFB with a block's feedback (the archives' tables of contents)
// and for a big-endian counter (the songs' note files). Anything else is refused with kCCUnimplemented.
#ifndef RSM_COMPAT_COMMONCRYPTOR_H
#define RSM_COMPAT_COMMONCRYPTOR_H

#include <stddef.h>
#include <stdint.h>

typedef int32_t CCCryptorStatus;
enum { kCCSuccess = 0, kCCParamError = -4300, kCCBufferTooSmall = -4301, kCCMemoryFailure = -4302, kCCUnimplemented = -4305 };
typedef uint32_t CCOperation;
enum { kCCEncrypt = 0, kCCDecrypt = 1 };
typedef uint32_t CCAlgorithm;
enum { kCCAlgorithmAES128 = 0, kCCAlgorithmAES = 0 };
typedef uint32_t CCOptions;
enum { kCCOptionPKCS7Padding = 1, kCCOptionECBMode = 2 };
typedef uint32_t CCMode;
enum { kCCModeECB = 1, kCCModeCBC = 2, kCCModeCFB = 3, kCCModeCTR = 4 };
typedef uint32_t CCPadding;
enum { ccNoPadding = 0, ccPKCS7Padding = 1 };
typedef uint32_t CCModeOptions;
enum { kCCModeOptionCTR_BE = 2 };
typedef struct rsm_cryptor *CCCryptorRef;

CCCryptorStatus CCCrypt(CCOperation op, CCAlgorithm alg, CCOptions options, const void *key, size_t key_length, const void *iv,
                        const void *in, size_t in_length, void *out, size_t out_room, size_t *moved);
CCCryptorStatus CCCryptorCreateWithMode(CCOperation op, CCMode mode, CCAlgorithm alg, CCPadding padding, const void *iv, const void *key,
                                        size_t key_length, const void *tweak, size_t tweak_length, int rounds, CCModeOptions options,
                                        CCCryptorRef *cryptor);
CCCryptorStatus CCCryptorUpdate(CCCryptorRef cryptor, const void *in, size_t in_length, void *out, size_t out_room, size_t *moved);
CCCryptorStatus CCCryptorRelease(CCCryptorRef cryptor);

#endif
