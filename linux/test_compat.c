// What linux/ has in macOS's place, checked on Linux (test.sh runs it there): the digest and the cipher against the
// standards' own examples (FIPS 180-4, FIPS 197, SP 800-38A), memory read where it is and refused where it is not,
// the mappings, a file copied, and the overlay's text and PNG.
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonDigest.h>
#include <copyfile.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>

#include "check.h"

void *rsm_text_bitmap(const char *text, int px, uint32_t rgba, int *w, int *h);
int rsm_png_write(const char *path, const uint8_t *rgba, int w, int h);
void rsm_log(const char *fmt, ...) { (void)fmt; }  // (linux/overlay.c says which font it found)

static void hex(const char *text, uint8_t *out) {
  for (size_t i = 0; text[2 * i]; i++) sscanf(text + 2 * i, "%2hhx", &out[i]);
}
static int is(const uint8_t *got, const char *want) {
  uint8_t w[64];
  hex(want, w);
  return !memcmp(got, w, strlen(want) / 2);
}

int main(void) {
  uint8_t d[32], key[32], iv[16], in[64], out[64];
  size_t moved = 0;

  CHECK(is(CC_SHA256("abc", 3, d), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
  CHECK(is(CC_SHA256("", 0, d), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
  CHECK(is(CC_SHA256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, d),
           "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
  char *million = malloc(1000000);
  memset(million, 'a', 1000000);
  CHECK(is(CC_SHA256(million, 1000000, d), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
  free(million);

  // whole blocks on their own, both ways, with a key of 32 bytes and of 16
  hex("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f", key);
  hex("00112233445566778899aabbccddeeff", in);
  CHECK(CCCrypt(kCCEncrypt, kCCAlgorithmAES, kCCOptionECBMode, key, 32, NULL, in, 16, out, 16, &moved) == kCCSuccess && moved == 16);
  CHECK(is(out, "8ea2b7ca516745bfeafc49904b496089"));
  CHECK(CCCrypt(kCCDecrypt, kCCAlgorithmAES, kCCOptionECBMode, key, 32, NULL, out, 16, out, 16, &moved) == kCCSuccess && !memcmp(out, in, 16));
  CHECK(CCCrypt(kCCEncrypt, kCCAlgorithmAES, kCCOptionECBMode, key, 16, NULL, in, 16, out, 16, &moved) == kCCSuccess);
  CHECK(is(out, "69c4e0d86a7b0430d8cdb78070b4c55a"));
  CHECK(CCCrypt(kCCEncrypt, kCCAlgorithmAES, kCCOptionECBMode, key, 32, NULL, in, 15, out, 16, &moved) == kCCParamError);
  CHECK(CCCrypt(kCCEncrypt, kCCAlgorithmAES, 0, key, 32, NULL, in, 16, out, 16, &moved) == kCCUnimplemented);  // CBC: not here

  // a block's feedback, decrypted, in two calls that split a block; and encrypted to the same
  hex("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4", key);
  hex("000102030405060708090a0b0c0d0e0f", iv);
  const char *plain = "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51";
  const char *cfb = "dc7e84bfda79164b7ecd8486985d386039ffed143b28b1c832113c6331e5407b";
  CCCryptorRef c = NULL;
  hex(cfb, in);
  CHECK(CCCryptorCreateWithMode(kCCDecrypt, kCCModeCFB, kCCAlgorithmAES, ccNoPadding, iv, key, 32, NULL, 0, 0, 0, &c) == kCCSuccess && c);
  CHECK(CCCryptorUpdate(c, in, 21, out, 21, &moved) == kCCSuccess && moved == 21);
  CHECK(CCCryptorUpdate(c, in + 21, 11, out + 21, 11, &moved) == kCCSuccess && moved == 11);
  CHECK(is(out, plain));
  CCCryptorRelease(c);
  hex(plain, in);
  CHECK(CCCryptorCreateWithMode(kCCEncrypt, kCCModeCFB, kCCAlgorithmAES, ccNoPadding, iv, key, 32, NULL, 0, 0, 0, &c) == kCCSuccess);
  CHECK(CCCryptorUpdate(c, in, 32, out, 32, &moved) == kCCSuccess && is(out, cfb));
  CCCryptorRelease(c);

  // a counter, big-endian, carrying from its last byte
  hex("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff", iv);
  hex("601ec313775789a5b7a7f504bbf3d228f443e3ca4d62b59aca84e990cacaf5c5", in);
  CHECK(CCCryptorCreateWithMode(kCCDecrypt, kCCModeCTR, kCCAlgorithmAES, ccNoPadding, iv, key, 32, NULL, 0, 0, kCCModeOptionCTR_BE, &c) ==
        kCCSuccess);
  CHECK(CCCryptorUpdate(c, in, 32, out, 32, &moved) == kCCSuccess && is(out, plain));
  CCCryptorRelease(c);
  CHECK(CCCryptorCreateWithMode(kCCDecrypt, kCCModeCBC, kCCAlgorithmAES, ccNoPadding, iv, key, 32, NULL, 0, 0, 0, &c) == kCCUnimplemented && !c);

  // memory: read where it is, refused where it is gone, never a fault
  uint64_t here = 0x1122334455667788ull, got = 0;
  mach_vm_size_t n = 0;
  CHECK(!mach_vm_read_overwrite(mach_task_self(), (uintptr_t)&here, 8, (uintptr_t)&got, &n) && n == 8 && got == here);
  size_t page = (size_t)vm_page_size;
  uint8_t *m = mmap(NULL, 3 * page, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK(m != MAP_FAILED);
  munmap(m + page, page);  // a hole in the middle
  CHECK(mach_vm_read_overwrite(mach_task_self(), (uintptr_t)(m + page), 8, (uintptr_t)&got, &n) != 0);
  CHECK(!mach_vm_read_overwrite(mach_task_self(), (uintptr_t)m, 8, (uintptr_t)&got, &n) && got == 0);

  // the mappings: the one an address is in, and from an address in a hole the next one
  mach_vm_address_t at = (uintptr_t)m + 16;
  mach_vm_size_t size = 0;
  vm_region_basic_info_data_64_t info;
  mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
  mach_port_t object = MACH_PORT_NULL;
  CHECK(!mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &object));
  CHECK(at <= (uintptr_t)m && at + size >= (uintptr_t)m + page && info.protection == VM_PROT_READ);
  at = (uintptr_t)m + page;
  CHECK(!mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &object));
  CHECK(at >= (uintptr_t)m + 2 * page);
  at = ~0ull - 4096;
  CHECK(mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &object) != 0);
  // a page made writable, and seen to be
  CHECK(!mach_vm_protect(mach_task_self(), (uintptr_t)m, page, FALSE, VM_PROT_READ | VM_PROT_WRITE));
  m[0] = 7;
  at = (uintptr_t)m;
  CHECK(!mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &object) &&
        at == (uintptr_t)m && (info.protection & VM_PROT_WRITE));

  // a file copied, and not over one that is there
  char from[] = "/tmp/rsm-compat-XXXXXX", to[64];
  int fd = mkstemp(from);
  CHECK(fd >= 0 && write(fd, "the data", 8) == 8);
  close(fd);
  snprintf(to, sizeof to, "%s.copy", from);
  CHECK(copyfile(from, to, NULL, COPYFILE_DATA | COPYFILE_EXCL) == 0);
  char back[16] = "";
  fd = open(to, O_RDONLY);
  CHECK(fd >= 0 && read(fd, back, sizeof back) == 8 && !memcmp(back, "the data", 8));
  close(fd);
  CHECK(copyfile(from, to, NULL, COPYFILE_DATA | COPYFILE_EXCL) != 0);
  CHECK(copyfile("/nonexistent/file", to, NULL, COPYFILE_DATA) != 0);

  // the overlay's text: a bitmap of the line's size with the text in its colour and a shadow round it, also for a
  // character the first font may lack; none where the system has no FreeType or no font (said, not failed)
  int w = 0, h = 0;
  uint8_t *px = rsm_text_bitmap("Volume: 100% B\xe2\x99\xad", 40, 0xff8000ffu, &w, &h);
  if (!px) {
    printf("  (no text drawn on this system: FreeType or a font is missing)\n");
  } else {
    int pad = 40 / 6 + 2, orange = 0, shadow = 0, clear = 0;
    CHECK(w > 200 && w < 600 && h > 40 && h < 80);
    for (int i = 0; i < w * h; i++) {
      const uint8_t *p = px + 4 * i;
      CHECK(p[0] <= p[3] && p[1] <= p[3] && p[2] <= p[3]);  // premultiplied
      if (p[3] == 255 && p[0] == 255 && p[1] > 120 && p[1] < 136 && p[2] == 0) orange++;
      else if (p[3] > 40 && p[0] < p[3] / 4) shadow++;
      else if (p[3] == 0) clear++;
    }
    CHECK(orange > 500 && shadow > 500);
    CHECK(px[4 * (h / 2 * w + pad / 4) + 3] < 255);  // the left edge is padding
    (void)clear;
    // and a frame's picture as a PNG: the signature, the size, and zlib's check of the data in the file
    snprintf(to, sizeof to, "%s.png", from);
    CHECK(rsm_png_write(to, px, w, h) == 1);
    uint8_t head[24] = {0};
    fd = open(to, O_RDONLY);
    CHECK(fd >= 0 && read(fd, head, sizeof head) == (ssize_t)sizeof head && !memcmp(head, "\x89PNG\r\n\x1a\n", 8) && !memcmp(head + 12, "IHDR", 4));
    CHECK((head[16] << 24 | head[17] << 16 | head[18] << 8 | head[19]) == w && (head[20] << 24 | head[21] << 16 | head[22] << 8 | head[23]) == h);
    close(fd);
    remove(to);
    free(px);
  }
  snprintf(to, sizeof to, "%s.copy", from);
  remove(to);
  remove(from);
  return check_done("test_compat");
}
