// Apple's <CommonCrypto/CommonDigest.h> for Linux: the one digest the library uses (linux/compat.c).
#ifndef RSM_COMPAT_COMMONDIGEST_H
#define RSM_COMPAT_COMMONDIGEST_H

#include <stdint.h>

#define CC_SHA256_DIGEST_LENGTH 32
typedef uint32_t CC_LONG;

// The SHA-256 of data[0..len) into md (32 bytes), which it returns.
unsigned char *CC_SHA256(const void *data, CC_LONG len, unsigned char *md);

#endif
