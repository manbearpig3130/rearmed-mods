// What the library takes from macOS that Linux has under another name or not at all, behind the headers of
// linux/compat: AES and SHA-256 (CommonCrypto), reading memory that may be gone and asking what is mapped (Mach),
// and a file copied (copyfile). Written here so that the library needs no library a system might not have.
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonDigest.h>
#include <copyfile.h>
#include <mach/mach.h>

// ------------------------------------------------------------------------------------------------
// SHA-256 (FIPS 180-4)
// ------------------------------------------------------------------------------------------------
static uint32_t rotr(uint32_t x, int n) { return x >> n | x << (32 - n); }

static void sha256_block(uint32_t h[8], const uint8_t *p) {
  static const uint32_t k[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
      0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
      0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
      0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
      0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
      0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  uint32_t w[64], v[8];
  for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
  for (int i = 16; i < 64; i++) {
    uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ w[i - 15] >> 3, s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ w[i - 2] >> 10;
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  memcpy(v, h, sizeof v);
  for (int i = 0; i < 64; i++) {
    uint32_t t1 = v[7] + (rotr(v[4], 6) ^ rotr(v[4], 11) ^ rotr(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
    uint32_t t2 = (rotr(v[0], 2) ^ rotr(v[0], 13) ^ rotr(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
    memmove(v + 1, v, 7 * sizeof *v);
    v[4] += t1, v[0] = t1 + t2;
  }
  for (int i = 0; i < 8; i++) h[i] += v[i];
}

unsigned char *CC_SHA256(const void *data, CC_LONG len, unsigned char *md) {
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  const uint8_t *p = data;
  size_t n = len;
  for (; n >= 64; p += 64, n -= 64) sha256_block(h, p);
  uint8_t last[128] = {0};
  size_t blocks = n < 56 ? 1 : 2;
  if (n) memcpy(last, p, n);
  last[n] = 0x80;
  uint64_t bits = (uint64_t)len * 8;
  for (int i = 0; i < 8; i++) last[blocks * 64 - 1 - (size_t)i] = (uint8_t)(bits >> (8 * i));
  for (size_t b = 0; b < blocks; b++) sha256_block(h, last + 64 * b);
  for (int i = 0; i < 8; i++) md[4 * i] = (uint8_t)(h[i] >> 24), md[4 * i + 1] = (uint8_t)(h[i] >> 16), md[4 * i + 2] = (uint8_t)(h[i] >> 8), md[4 * i + 3] = (uint8_t)h[i];
  return md;
}

// ------------------------------------------------------------------------------------------------
// AES (FIPS 197), a byte at a time: the library's uses are a profile, an archive's table of contents, a song's notes
// ------------------------------------------------------------------------------------------------
static uint8_t g_sbox[256], g_inverse[256];
static pthread_once_t g_tables_once = PTHREAD_ONCE_INIT;

static uint8_t rotl8(uint8_t x, int n) { return (uint8_t)(x << n | x >> (8 - n)); }
static uint8_t xtime(uint8_t x) { return (uint8_t)(x << 1 ^ (x & 0x80 ? 0x1b : 0)); }
static uint8_t gmul(uint8_t a, uint8_t b) {
  uint8_t r = 0;
  for (; b; b >>= 1, a = xtime(a))
    if (b & 1) r ^= a;
  return r;
}

// The substitution box from its definition: the inverse in the field, then the affine map
static void make_tables(void) {
  uint8_t p = 1, q = 1;
  do {
    p = (uint8_t)(p ^ xtime(p));  // p times 3
    q ^= (uint8_t)(q << 1), q ^= (uint8_t)(q << 2), q ^= (uint8_t)(q << 4);  // q divided by 3
    if (q & 0x80) q ^= 0x09;
    g_sbox[p] = (uint8_t)(q ^ rotl8(q, 1) ^ rotl8(q, 2) ^ rotl8(q, 3) ^ rotl8(q, 4) ^ 0x63);
  } while (p != 1);
  g_sbox[0] = 0x63;
  for (int i = 0; i < 256; i++) g_inverse[g_sbox[i]] = (uint8_t)i;
}

typedef struct {
  uint8_t round_key[240];
  int rounds;
} aes_key;

static int aes_set_key(aes_key *k, const uint8_t *key, size_t length) {
  if (length != 16 && length != 24 && length != 32) return -1;
  pthread_once(&g_tables_once, make_tables);
  int nk = (int)length / 4;
  k->rounds = nk + 6;
  memcpy(k->round_key, key, length);
  uint8_t rcon = 1;
  for (int i = nk; i < 4 * (k->rounds + 1); i++) {
    uint8_t t[4];
    memcpy(t, k->round_key + 4 * (i - 1), 4);
    if (i % nk == 0) {
      uint8_t first = t[0];
      t[0] = g_sbox[t[1]] ^ rcon, t[1] = g_sbox[t[2]], t[2] = g_sbox[t[3]], t[3] = g_sbox[first];
      rcon = xtime(rcon);
    } else if (nk > 6 && i % nk == 4) {
      for (int b = 0; b < 4; b++) t[b] = g_sbox[t[b]];
    }
    for (int b = 0; b < 4; b++) k->round_key[4 * i + b] = k->round_key[4 * (i - nk) + b] ^ t[b];
  }
  return 0;
}

// The state is 4 columns of 4 bytes, in the order of the block's bytes: byte 4c + r is row r of column c
static void aes_encrypt(const aes_key *k, const uint8_t in[16], uint8_t out[16]) {
  uint8_t s[16], t[16];
  for (int i = 0; i < 16; i++) s[i] = in[i] ^ k->round_key[i];
  for (int round = 1; round <= k->rounds; round++) {
    for (int c = 0; c < 4; c++)
      for (int r = 0; r < 4; r++) t[4 * c + r] = g_sbox[s[4 * ((c + r) & 3) + r]];
    for (int c = 0; c < 4; c++) {
      const uint8_t *a = t + 4 * c;
      uint8_t *o = s + 4 * c;
      if (round == k->rounds) {
        memcpy(o, a, 4);
        continue;
      }
      o[0] = xtime(a[0]) ^ xtime(a[1]) ^ a[1] ^ a[2] ^ a[3];
      o[1] = a[0] ^ xtime(a[1]) ^ xtime(a[2]) ^ a[2] ^ a[3];
      o[2] = a[0] ^ a[1] ^ xtime(a[2]) ^ xtime(a[3]) ^ a[3];
      o[3] = xtime(a[0]) ^ a[0] ^ a[1] ^ a[2] ^ xtime(a[3]);
    }
    for (int i = 0; i < 16; i++) s[i] ^= k->round_key[16 * round + i];
  }
  memcpy(out, s, 16);
}

static void aes_decrypt(const aes_key *k, const uint8_t in[16], uint8_t out[16]) {
  uint8_t s[16], t[16];
  for (int i = 0; i < 16; i++) s[i] = in[i] ^ k->round_key[16 * k->rounds + i];
  for (int round = k->rounds - 1; round >= 0; round--) {
    for (int c = 0; c < 4; c++)
      for (int r = 0; r < 4; r++) t[4 * c + r] = g_inverse[s[4 * ((c - r) & 3) + r]];
    for (int i = 0; i < 16; i++) t[i] ^= k->round_key[16 * round + i];
    for (int c = 0; c < 4; c++) {
      const uint8_t *a = t + 4 * c;
      uint8_t *o = s + 4 * c;
      if (!round) {
        memcpy(o, a, 4);
        continue;
      }
      o[0] = gmul(a[0], 14) ^ gmul(a[1], 11) ^ gmul(a[2], 13) ^ gmul(a[3], 9);
      o[1] = gmul(a[0], 9) ^ gmul(a[1], 14) ^ gmul(a[2], 11) ^ gmul(a[3], 13);
      o[2] = gmul(a[0], 13) ^ gmul(a[1], 9) ^ gmul(a[2], 14) ^ gmul(a[3], 11);
      o[3] = gmul(a[0], 11) ^ gmul(a[1], 13) ^ gmul(a[2], 9) ^ gmul(a[3], 14);
    }
  }
  memcpy(out, s, 16);
}

// Whole blocks, each on its own (ECB), with no padding: the one form the library uses this call in.
CCCryptorStatus CCCrypt(CCOperation op, CCAlgorithm alg, CCOptions options, const void *key, size_t key_length, const void *iv,
                        const void *in, size_t in_length, void *out, size_t out_room, size_t *moved) {
  (void)iv;
  aes_key k;
  if (alg != kCCAlgorithmAES || options != kCCOptionECBMode || op > kCCDecrypt) return kCCUnimplemented;
  if (in_length % 16 || aes_set_key(&k, key, key_length)) return kCCParamError;
  if (out_room < in_length) return kCCBufferTooSmall;
  for (size_t at = 0; at < in_length; at += 16) {
    uint8_t block[16];  // in and out may be one buffer
    memcpy(block, (const uint8_t *)in + at, 16);
    if (op == kCCEncrypt) aes_encrypt(&k, block, (uint8_t *)out + at);
    else aes_decrypt(&k, block, (uint8_t *)out + at);
  }
  if (moved) *moved = in_length;
  return kCCSuccess;
}

// A stream: cipher feedback of a whole block (CFB), or a counter that counts as one big-endian number (CTR). Both
// run the cipher forwards whichever way the data goes.
struct rsm_cryptor {
  aes_key key;
  CCMode mode;
  CCOperation op;
  uint8_t state[16];   // CFB: the last block of ciphertext; CTR: the counter
  uint8_t stream[16];  // the cipher of it
  int used;            // bytes of stream used; 16: the next byte needs a new block
};

CCCryptorStatus CCCryptorCreateWithMode(CCOperation op, CCMode mode, CCAlgorithm alg, CCPadding padding, const void *iv, const void *key,
                                        size_t key_length, const void *tweak, size_t tweak_length, int rounds, CCModeOptions options,
                                        CCCryptorRef *cryptor) {
  (void)tweak, (void)tweak_length, (void)rounds;
  if (!cryptor) return kCCParamError;
  *cryptor = NULL;
  if (alg != kCCAlgorithmAES || padding != ccNoPadding || op > kCCDecrypt) return kCCUnimplemented;
  if (mode != kCCModeCFB && !(mode == kCCModeCTR && options == kCCModeOptionCTR_BE)) return kCCUnimplemented;
  struct rsm_cryptor *c = calloc(1, sizeof *c);
  if (!c) return kCCMemoryFailure;
  if (aes_set_key(&c->key, key, key_length)) {
    free(c);
    return kCCParamError;
  }
  c->mode = mode, c->op = op, c->used = 16;
  if (iv) memcpy(c->state, iv, 16);
  *cryptor = c;
  return kCCSuccess;
}

CCCryptorStatus CCCryptorUpdate(CCCryptorRef c, const void *in, size_t in_length, void *out, size_t out_room, size_t *moved) {
  if (!c || (!in && in_length)) return kCCParamError;
  if (out_room < in_length) return kCCBufferTooSmall;
  const uint8_t *from = in;
  uint8_t *to = out;
  for (size_t i = 0; i < in_length; i++) {
    if (c->used == 16) {
      aes_encrypt(&c->key, c->state, c->stream);
      c->used = 0;
      if (c->mode == kCCModeCTR)
        for (int b = 15; b >= 0 && !++c->state[b]; b--) {}
    }
    uint8_t given = from[i], made = given ^ c->stream[c->used];
    if (c->mode == kCCModeCFB) c->state[c->used] = c->op == kCCEncrypt ? made : given;
    to[i] = made;
    c->used++;
  }
  if (moved) *moved = in_length;
  return kCCSuccess;
}

CCCryptorStatus CCCryptorRelease(CCCryptorRef c) {
  free(c);
  return kCCSuccess;
}

// ------------------------------------------------------------------------------------------------
// Memory: read without a fault, and what is mapped where
// ------------------------------------------------------------------------------------------------
mach_port_t rsm_mach_task_self(void) { return 1; }
uint64_t rsm_vm_page_size(void) { return (uint64_t)sysconf(_SC_PAGESIZE); }

// The kernel copies from this process's own memory as it would from another's, and answers a part that is not
// there with an error where a plain read would fault.
kern_return_t mach_vm_read_overwrite(vm_map_t task, mach_vm_address_t address, mach_vm_size_t size, mach_vm_address_t data,
                                     mach_vm_size_t *got) {
  (void)task;
  struct iovec to = {(void *)(uintptr_t)data, (size_t)size}, from = {(void *)(uintptr_t)address, (size_t)size};
  ssize_t n = size ? process_vm_readv(getpid(), &to, 1, &from, 1, 0) : 0;
  if (got) *got = n > 0 ? (mach_vm_size_t)n : 0;
  return n == (ssize_t)size ? KERN_SUCCESS : KERN_INVALID_ADDRESS;
}

// The mappings, from /proc/self/maps, read once for a walk through them: a walk asks for rising addresses a
// moment apart, so the list is read again when an address is below the one before it or the list is 50 ms old.
typedef struct {
  uint64_t lo, hi;
  int protection;
} mapping;
static pthread_mutex_t g_maps_lock = PTHREAD_MUTEX_INITIALIZER;
static mapping *g_maps;
static size_t g_nmaps, g_maps_room;
static uint64_t g_maps_last;
static double g_maps_read;

static double seconds(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static void read_maps(void) {
  FILE *f = fopen("/proc/self/maps", "r");
  g_nmaps = 0;
  if (!f) return;
  char line[1024];
  while (fgets(line, sizeof line, f)) {
    unsigned long long lo, hi;
    char p[5] = "";
    if (sscanf(line, "%llx-%llx %4s", &lo, &hi, p) != 3) continue;
    if (g_nmaps == g_maps_room) {
      size_t room = g_maps_room ? 2 * g_maps_room : 512;
      mapping *m = realloc(g_maps, room * sizeof *m);
      if (!m) break;
      g_maps = m, g_maps_room = room;
    }
    g_maps[g_nmaps++] = (mapping){lo, hi, (p[0] == 'r' ? VM_PROT_READ : 0) | (p[1] == 'w' ? VM_PROT_WRITE : 0) | (p[2] == 'x' ? VM_PROT_EXECUTE : 0)};
  }
  fclose(f);
  g_maps_read = seconds();
}

kern_return_t mach_vm_region(vm_map_t task, mach_vm_address_t *address, mach_vm_size_t *size, vm_region_flavor_t flavor,
                             vm_region_info_t info, mach_msg_type_number_t *count, mach_port_t *object) {
  (void)task, (void)count;
  if (flavor != VM_REGION_BASIC_INFO_64 || !address || !size || !info) return KERN_INVALID_ADDRESS;
  kern_return_t r = KERN_INVALID_ADDRESS;
  pthread_mutex_lock(&g_maps_lock);
  if (!g_nmaps || *address < g_maps_last || seconds() - g_maps_read > 0.05) read_maps();
  g_maps_last = *address;
  size_t lo = 0, hi = g_nmaps;  // the first mapping that ends after the address
  while (lo < hi) {
    size_t mid = (lo + hi) / 2;
    if (g_maps[mid].hi > *address) hi = mid;
    else lo = mid + 1;
  }
  if (lo < g_nmaps) {
    vm_region_basic_info_data_64_t *out = (vm_region_basic_info_data_64_t *)info;
    memset(out, 0, sizeof *out);
    out->protection = out->max_protection = g_maps[lo].protection;
    *address = g_maps[lo].lo, *size = g_maps[lo].hi - g_maps[lo].lo;
    if (object) *object = 0;
    r = KERN_SUCCESS;
  }
  pthread_mutex_unlock(&g_maps_lock);
  return r;
}

// The game's code is mapped to run here (on the Mac it is data the translated code reads), and a page of it made
// writable for a constant must go on running: what the page may be run as is kept.
kern_return_t mach_vm_protect(vm_map_t task, mach_vm_address_t address, mach_vm_size_t size, boolean_t set_maximum, vm_prot_t protection) {
  (void)set_maximum;
  mach_vm_address_t at = address;
  mach_vm_size_t len = 0;
  vm_region_basic_info_data_64_t now;
  mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
  int keep = !mach_vm_region(task, &at, &len, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&now, &count, NULL) && at <= address
                 ? now.protection & VM_PROT_EXECUTE
                 : 0;
  protection |= keep;
  int prot = (protection & VM_PROT_READ ? PROT_READ : 0) | (protection & VM_PROT_WRITE ? PROT_WRITE : 0) |
             (protection & VM_PROT_EXECUTE ? PROT_EXEC : 0);
  pthread_mutex_lock(&g_maps_lock);
  g_nmaps = 0;  // the list is no longer what is mapped
  pthread_mutex_unlock(&g_maps_lock);
  return mprotect((void *)(uintptr_t)address, (size_t)size, prot) ? KERN_INVALID_ADDRESS : KERN_SUCCESS;
}

// ------------------------------------------------------------------------------------------------
// copyfile: a file's data to another file
// ------------------------------------------------------------------------------------------------
int copyfile(const char *from, const char *to, copyfile_state_t state, copyfile_flags_t flags) {
  (void)state;
  int in = open(from, O_RDONLY | O_CLOEXEC);
  if (in < 0) return -1;
  int out = open(to, O_WRONLY | O_CREAT | O_CLOEXEC | (flags & COPYFILE_EXCL ? O_EXCL : O_TRUNC), 0644);
  if (out < 0) {
    int e = errno;
    close(in);
    errno = e;
    return -1;
  }
  char buf[65536];
  ssize_t n;
  int failed = 0, e = 0;
  while (!failed && (n = read(in, buf, sizeof buf)) != 0) {
    if (n < 0) {
      if (errno == EINTR) continue;
      failed = 1, e = errno;
      break;
    }
    for (ssize_t done = 0; done < n && !failed;) {
      ssize_t w = write(out, buf + done, (size_t)(n - done));
      if (w < 0 && errno == EINTR) continue;
      if (w < 0) failed = 1, e = errno;
      else done += w;
    }
  }
  close(in);
  if (close(out) && !failed) failed = 1, e = errno;
  if (failed) {
    unlink(to);
    errno = e;
    return -1;
  }
  return 0;
}

// ------------------------------------------------------------------------------------------------
// Core Audio's calls on devices (compat/CoreAudio/CoreAudio.h): RS Re-ARMed's own layer, found in the program
// ------------------------------------------------------------------------------------------------
#include <CoreAudio/CoreAudio.h>
#include <dlfcn.h>

enum { kAudioHardwareUnspecifiedError = RSM_FOURCC('w', 'h', 'a', 't') };

// The layer's function NAME, or NULL (told once) where the program has not got it
static void *layer(const char *name) {
  static int told;
  void *f = dlsym(RTLD_DEFAULT, name);
  if (!f && !told) {
    told = 1;
    fprintf(stderr, "[rearmed-mods] no %s in this RS Re-ARMed: the mods see no audio devices\n", name);
  }
  return f;
}
// (DECL declares f: the function's pointer, as `int (*f)(int)`)
#define LAYER(DECL, name) \
  static DECL;            \
  if (!f) f = (__typeof__(f))layer(name)

OSStatus AudioObjectGetPropertyData(AudioObjectID obj, const AudioObjectPropertyAddress *a, UInt32 qsize,
                                    const void *q, UInt32 *size, void *out) {
  LAYER(OSStatus (*f)(AudioObjectID, const AudioObjectPropertyAddress *, UInt32, const void *, UInt32 *, void *),
        "dw_AudioObjectGetPropertyData");
  return f ? f(obj, a, qsize, q, size, out) : kAudioHardwareUnspecifiedError;
}

OSStatus AudioObjectGetPropertyDataSize(AudioObjectID obj, const AudioObjectPropertyAddress *a, UInt32 qsize,
                                        const void *q, UInt32 *size) {
  LAYER(OSStatus (*f)(AudioObjectID, const AudioObjectPropertyAddress *, UInt32, const void *, UInt32 *),
        "dw_AudioObjectGetPropertyDataSize");
  return f ? f(obj, a, qsize, q, size) : kAudioHardwareUnspecifiedError;
}

OSStatus AudioObjectSetPropertyData(AudioObjectID obj, const AudioObjectPropertyAddress *a, UInt32 qsize,
                                    const void *q, UInt32 size, const void *in) {
  LAYER(OSStatus (*f)(AudioObjectID, const AudioObjectPropertyAddress *, UInt32, const void *, UInt32, const void *),
        "dw_AudioObjectSetPropertyData");
  return f ? f(obj, a, qsize, q, size, in) : kAudioHardwareUnspecifiedError;
}

Boolean AudioObjectHasProperty(AudioObjectID obj, const AudioObjectPropertyAddress *a) {
  LAYER(Boolean (*f)(AudioObjectID, const AudioObjectPropertyAddress *), "dw_AudioObjectHasProperty");
  return f ? f(obj, a) : 0;
}

OSStatus AudioObjectIsPropertySettable(AudioObjectID obj, const AudioObjectPropertyAddress *a, Boolean *settable) {
  *settable = AudioObjectHasProperty(obj, a);
  return 0;
}

Boolean CFStringGetCString(CFStringRef s, char *buffer, CFIndex size, CFStringEncoding encoding) {
  LAYER(Boolean (*f)(CFStringRef, char *, CFIndex, CFStringEncoding), "dw_CFStringGetCString");
  return f ? f(s, buffer, size, encoding) : 0;
}

void CFRelease(const void *object) {
  LAYER(void (*f)(const void *), "dw_CFRelease");
  if (f && object) f(object);
}
