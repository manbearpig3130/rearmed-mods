// A plain PC song archive seen as a Mac one. See plain_pc.h.
//
// A PSARC (big-endian): a 32-byte header (magic, version, "zlib", the table's length with the header, an entry's
// size, the number of entries, the block size, flags: 4 = the table encrypted), the entries (an MD5 of the name, the
// index of the first block's length, the size, the offset: 16 + 4 + 5 + 5 bytes), then each block's stored length
// (0: a whole block, not compressed), then the files' blocks. Entry 0 is the list of the others' names, one a line.
// The Mac archive made here keeps the PC one's entries in their order, each with its blocks as they are, but for the
// list of names and the graphs that change, which are compressed anew.
#include "plain_pc.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#define HEADER 32
#define ENTRY 30
#define MAX_ENTRIES 1000000
#define MAX_TOC (64u << 20)
#define MAX_TEXT (64u << 20)  // a list of names or a graph
#define MAX_NAME 1024

// ---- MD5 (RFC 1321): the table of contents names each file by the MD5 of its name -----------------------------------
static const uint32_t MD5_K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
};
static const uint8_t MD5_S[16] = {7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21};

static void md5_block(uint32_t h[4], const uint8_t *p) {
  uint32_t m[16];
  for (int i = 0; i < 16; i++)
    m[i] = p[4 * i] | (uint32_t)p[4 * i + 1] << 8 | (uint32_t)p[4 * i + 2] << 16 | (uint32_t)p[4 * i + 3] << 24;
  uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
  for (int i = 0; i < 64; i++) {
    uint32_t f;
    int g;
    if (i < 16) {
      f = (b & c) | (~b & d);
      g = i;
    } else if (i < 32) {
      f = (d & b) | (~d & c);
      g = (5 * i + 1) & 15;
    } else if (i < 48) {
      f = b ^ c ^ d;
      g = (3 * i + 5) & 15;
    } else {
      f = c ^ (b | ~d);
      g = (7 * i) & 15;
    }
    f += a + MD5_K[i] + m[g];
    const int s = MD5_S[(i >> 4) * 4 + (i & 3)];
    a = d;
    d = c;
    c = b;
    b += f << s | f >> (32 - s);
  }
  h[0] += a;
  h[1] += b;
  h[2] += c;
  h[3] += d;
}

void pp_md5(const void *data, size_t n, uint8_t out[16]) {
  uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
  const uint8_t *p = data;
  size_t i = 0;
  for (; i + 64 <= n; i += 64) md5_block(h, p + i);
  uint8_t tail[128] = {0};
  const size_t r = n - i, t = r + 9 <= 64 ? 64 : 128;
  if (r) memcpy(tail, p + i, r);
  tail[r] = 0x80;
  const uint64_t bits = (uint64_t)n * 8;
  for (int k = 0; k < 8; k++) tail[t - 8 + k] = (uint8_t)(bits >> (8 * k));
  md5_block(h, tail);
  if (t == 128) md5_block(h, tail + 64);
  for (int k = 0; k < 16; k++) out[k] = (uint8_t)(h[k / 4] >> (8 * (k % 4)));
}

// ---- the names and the graph -----------------------------------------------------------------------------------
static const struct {
  const char *pc, *mac;
} MOVES[] = {{"songs/bin/generic/", "songs/bin/macos/"}, {"audio/windows/", "audio/mac/"}};

int pp_mac_name(const char *pc, char *out, size_t n) {
  for (size_t i = 0; i < sizeof MOVES / sizeof *MOVES; i++) {
    const size_t l = strlen(MOVES[i].pc);
    if (!strncasecmp(pc, MOVES[i].pc, l)) {
      const int w = snprintf(out, n, "%s%s", MOVES[i].mac, pc + l);
      return w < 0 || (size_t)w >= n ? -1 : 1;
    }
  }
  const int w = snprintf(out, n, "%s", pc);
  return w < 0 || (size_t)w >= n ? -1 : 0;
}

// In the graph each is a quoted string's start: a folder, or a file's path in it, and the sound's tag
static const struct {
  const char *pc, *mac;
} GRAPH[] = {{"\"/songs/bin/generic", "\"/songs/bin/macos"}, {"\"/audio/windows", "\"/audio/mac"}, {"\"dx9\"", "\"macos\""}};

char *pp_mac_graph(const char *text, size_t n, size_t *out_n) {
  char *out = malloc(n + n / 2 + 16);  // "dx9" to "macos" grows the most: 5 bytes to 7
  if (!out) return NULL;
  size_t o = 0;
  for (size_t i = 0; i < n;) {
    size_t k = 0, l = 0;
    if (text[i] == '"')
      for (; k < sizeof GRAPH / sizeof *GRAPH; k++) {
        l = strlen(GRAPH[k].pc);
        if (l <= n - i && !memcmp(text + i, GRAPH[k].pc, l)) break;
      }
    if (text[i] == '"' && k < sizeof GRAPH / sizeof *GRAPH) {
      const size_t m = strlen(GRAPH[k].mac);
      memcpy(out + o, GRAPH[k].mac, m);
      o += m;
      i += l;
    } else {
      out[o++] = text[i++];
    }
  }
  *out_n = o;
  return out;
}

// ---- reading the PC archive ------------------------------------------------------------------------------------
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t be40(const uint8_t *p) { return (uint64_t)p[0] << 32 | be32(p + 1); }
static void put32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (24 - 8 * i));
}
static void put40(uint8_t *p, uint64_t v) {
  p[0] = (uint8_t)(v >> 32);
  put32(p + 1, (uint32_t)v);
}

int pp_probe(const uint8_t *h, size_t n) {
  if (n < HEADER || (memcmp(h, "PSAR", 4) && memcmp(h, "PSXR", 4)) || memcmp(h + 8, "zlib", 4)) return PP_NOT_PSARC;
  return be32(h + 28) & 4 ? PP_ENCRYPTED : PP_PLAIN;
}

static int read_at(int fd, void *buf, size_t n, int64_t off) {
  uint8_t *p = buf;
  while (n) {
    const ssize_t r = pread(fd, p, n, off);
    if (r < 0 && errno == EINTR) continue;
    if (r <= 0) return -1;
    p += r;
    n -= (size_t)r;
    off += r;
  }
  return 0;
}

typedef struct {
  uint8_t md5[16];
  uint32_t zindex, nblocks;
  uint64_t size, offset, stored;  // uncompressed; where its blocks start; their bytes
} entry;

typedef struct {
  int fd;
  uint32_t bsize;
  const uint32_t *zl;  // each block's stored length (0: a whole block)
} archive;

static uint64_t stored_len(const archive *a, uint32_t z) { return a->zl[z] ? a->zl[z] : a->bsize; }

// A block's bytes, want of them (the block size, or what is left of the file): inflated, or as they are
static int unblock(const archive *a, uint32_t z, const uint8_t *in, uint64_t in_n, uint8_t *out, uint64_t want) {
  if (a->zl[z] && in_n >= 2 && in[0] == 0x78) {
    uLongf got = (uLongf)want;
    if (uncompress(out, &got, in, (uLong)in_n) == Z_OK && got == want) return 0;
  }
  if (in_n != want) return -1;
  memcpy(out, in, want);
  return 0;
}

// The first `limit` bytes of an entry (all of it when limit is its size or more), malloc'ed and terminated
static uint8_t *entry_bytes(const archive *a, const entry *e, uint64_t limit, uint64_t *got) {
  const uint64_t n = e->size < limit ? e->size : limit;
  uint8_t *out = malloc(n + 1), *in = malloc(a->bsize);
  uint64_t done = 0, at = e->offset;
  for (uint32_t b = 0; out && in && done < n && b < e->nblocks; b++) {
    const uint32_t z = e->zindex + b;
    const uint64_t sl = stored_len(a, z), left = e->size - (uint64_t)b * a->bsize;
    const uint64_t want = left < a->bsize ? left : a->bsize;
    uint8_t *dst = done + want <= n ? out + done : NULL;
    uint8_t *tmp = dst ? NULL : malloc(want);
    if (sl > a->bsize || read_at(a->fd, in, sl, (int64_t)at) || (!dst && !tmp) ||
        unblock(a, z, in, sl, dst ? dst : tmp, want)) {
      free(tmp);
      free(out);
      out = NULL;
      break;
    }
    if (tmp) memcpy(out + done, tmp, n - done);
    free(tmp);
    done += dst ? want : n - done;
    at += sl;
  }
  free(in);
  if (!out) return NULL;
  out[n] = 0;
  *got = n;
  return out;
}

// data in blocks of bsize, each compressed: the blocks one after the other, their stored lengths (as the table
// has them) in *zl, malloc'ed
static uint8_t *pack(const uint8_t *data, uint64_t n, uint32_t bsize, uint32_t **zl, uint32_t *nblocks, uint64_t *total) {
  const uint32_t nb = (uint32_t)((n + bsize - 1) / bsize);
  uint8_t *out = malloc(nb * (uint64_t)compressBound(bsize) + 1);
  uint32_t *lens = malloc((nb + 1) * sizeof *lens);
  uint64_t o = 0;
  for (uint32_t b = 0; out && lens && b < nb; b++) {
    const uint64_t at = (uint64_t)b * bsize, k = n - at < bsize ? n - at : bsize;
    uLongf got = compressBound((uLong)k);
    if (compress2(out + o, &got, data + at, (uLong)k, Z_BEST_COMPRESSION) != Z_OK || got >= k) {
      memcpy(out + o, data + at, k);  // stored as it is: a whole block's length is 0 in the table
      got = (uLongf)k;
      lens[b] = k == bsize ? 0 : (uint32_t)k;
    } else {
      lens[b] = (uint32_t)got;
    }
    o += got;
  }
  if (!out || !lens) {
    free(out);
    free(lens);
    return NULL;
  }
  *zl = lens;
  *nblocks = nb;
  *total = o;
  return out;
}

// ---- the Mac archive -------------------------------------------------------------------------------------------
typedef struct {
  int64_t at, len;
  const uint8_t *mem;  // its bytes, or NULL: the PC archive's at `from`
  int64_t from;
} piece;

struct pp_archive {
  int64_t size;
  int npieces, moved;
  piece *pieces;
  uint8_t *toc;
  uint8_t **owned;
  int nowned;
};

int64_t pp_size(const pp_archive *a) { return a->size; }
int pp_moved(const pp_archive *a) { return a->moved; }

void pp_free(pp_archive *a) {
  if (!a) return;
  for (int i = 0; i < a->nowned; i++) free(a->owned[i]);
  free(a->owned);
  free(a->pieces);
  free(a->toc);
  free(a);
}

int64_t pp_read(const pp_archive *a, int fd, void *buf, uint64_t n, int64_t off) {
  if (off < 0) return -1;
  if (off >= a->size) return 0;
  if (n > (uint64_t)(a->size - off)) n = (uint64_t)(a->size - off);
  int lo = 0, hi = a->npieces - 1;  // the piece off is in
  while (lo < hi) {
    const int mid = (lo + hi + 1) / 2;
    if (a->pieces[mid].at <= off)
      lo = mid;
    else
      hi = mid - 1;
  }
  uint8_t *out = buf;
  uint64_t done = 0;
  for (int i = lo; i < a->npieces && done < n; i++) {
    const piece *p = &a->pieces[i];
    const int64_t in = off + (int64_t)done - p->at;
    uint64_t k = (uint64_t)(p->len - in);
    if (k > n - done) k = n - done;
    if (p->mem)
      memcpy(out + done, p->mem + in, k);
    else if (read_at(fd, out + done, k, p->from + in))
      return done ? (int64_t)done : -1;
    done += k;
  }
  return (int64_t)done;
}

#define FAIL(...)                              \
  do {                                         \
    if (why) snprintf(why, why_n, __VA_ARGS__); \
    goto fail;                                 \
  } while (0)

static int ends_with(const char *s, const char *tail) {
  const size_t a = strlen(s), b = strlen(tail);
  return a >= b && !strcasecmp(s + a - b, tail);
}

pp_archive *pp_build(int fd, char *why, size_t why_n) {
  uint8_t hd[HEADER], *toc = NULL, *names = NULL, *list = NULL;
  uint32_t *zl = NULL;
  entry *e = NULL;
  char **pc = NULL, **mac = NULL;
  uint8_t **data = NULL;  // an entry's new bytes, when it changes
  uint64_t *data_n = NULL;
  pp_archive *out = NULL;
  uint32_t n = 0;
  if (why && why_n) *why = 0;
  if (read_at(fd, hd, HEADER, 0)) FAIL("too short for a song archive");
  const int kind = pp_probe(hd, HEADER);
  if (kind == PP_NOT_PSARC) FAIL("not a song archive");
  if (kind == PP_ENCRYPTED) FAIL("its table of contents is encrypted");
  const uint32_t toclen = be32(hd + 12), esize = be32(hd + 16), bsize = be32(hd + 24);
  n = be32(hd + 20);
  if (esize != ENTRY || n < 1 || n > MAX_ENTRIES || bsize < 1024 || bsize > (1u << 24) || (bsize & (bsize - 1)) ||
      toclen > MAX_TOC || toclen < HEADER + (uint64_t)n * ENTRY)
    FAIL("its table of contents can't be read");
  struct stat st;
  if (fstat(fd, &st)) FAIL("no size");
  unsigned w = 1;  // a block length's bytes: enough for bsize - 1
  while (w < 4 && ((uint64_t)1 << (8 * w)) < bsize) w++;
  if (!(toc = malloc(toclen)) || read_at(fd, toc, toclen, 0)) FAIL("its table of contents can't be read");
  const uint64_t nb = (toclen - HEADER - (uint64_t)n * ENTRY) / w;
  if (!(zl = malloc((nb + 1) * sizeof *zl)) || !(e = calloc(n, sizeof *e))) FAIL("no memory");
  for (uint64_t b = 0; b < nb; b++) {
    const uint8_t *p = toc + HEADER + (uint64_t)n * ENTRY + b * w;
    uint32_t v = 0;
    for (unsigned k = 0; k < w; k++) v = v << 8 | p[k];
    zl[b] = v;
  }
  archive a = {fd, bsize, zl};
  for (uint32_t i = 0; i < n; i++) {
    const uint8_t *p = toc + HEADER + (uint64_t)i * ENTRY;
    memcpy(e[i].md5, p, 16);
    e[i].zindex = be32(p + 16);
    e[i].size = be40(p + 20);
    e[i].offset = be40(p + 25);
    const uint64_t blocks = (e[i].size + bsize - 1) / bsize;
    if (blocks > nb || e[i].zindex > nb - blocks) FAIL("entry %u's blocks aren't in the table", i);
    e[i].nblocks = (uint32_t)blocks;
    for (uint32_t b = 0; b < e[i].nblocks; b++) e[i].stored += stored_len(&a, e[i].zindex + b);
    if (e[i].offset > (uint64_t)st.st_size || e[i].stored > (uint64_t)st.st_size - e[i].offset)
      FAIL("entry %u is past the end of the file", i);
  }
  // the names
  uint64_t names_n = 0;
  if (e[0].size > MAX_TEXT || !(names = entry_bytes(&a, &e[0], e[0].size, &names_n))) FAIL("its list of names can't be read");
  if (!(pc = calloc(n, sizeof *pc)) || !(mac = calloc(n, sizeof *mac)) || !(data = calloc(n, sizeof *data)) ||
      !(data_n = calloc(n, sizeof *data_n)))
    FAIL("no memory");
  const int newline_end = names_n && names[names_n - 1] == '\n';
  {
    char *s = (char *)names;
    uint32_t k = 1;
    for (;;) {
      char *nl = strchr(s, '\n');
      if (nl) *nl = 0;
      if (*s || nl) {
        if (k >= n) FAIL("its list has more names than entries");
        pc[k++] = s;
      }
      if (!nl || !nl[1]) break;
      s = nl + 1;
    }
    if (k != n) FAIL("its list has %u names for %u entries", k - 1, n - 1);
  }
  out = calloc(1, sizeof *out);
  if (!out) FAIL("no memory");
  uint64_t list_n = 0;
  for (uint32_t i = 1; i < n; i++) {
    char m[MAX_NAME];
    const int moved = pp_mac_name(pc[i], m, sizeof m);
    if (moved < 0 || !(mac[i] = strdup(m))) FAIL("a name too long: %.80s", pc[i]);
    out->moved += moved;
    list_n += strlen(m) + 1;
  }
  // its charts are plain: a song file's header (magic 0x4a, flags) is its first 8 bytes, flags 2 is encrypted
  for (uint32_t i = 1; i < n; i++) {
    if (!ends_with(pc[i], ".sng")) continue;
    uint64_t got = 0;
    uint8_t *h = entry_bytes(&a, &e[i], 8, &got);
    if (!h || got < 8) {
      free(h);
      FAIL("a chart can't be read: %.80s", pc[i]);
    }
    const uint32_t magic = h[0] | (uint32_t)h[1] << 8 | (uint32_t)h[2] << 16 | (uint32_t)h[3] << 24;
    const uint32_t flags = h[4] | (uint32_t)h[5] << 8 | (uint32_t)h[6] << 16 | (uint32_t)h[7] << 24;
    free(h);
    if (magic == 0x4a && (flags & 2)) FAIL("its charts are encrypted");
  }
  // the graphs
  for (uint32_t i = 1; i < n; i++) {
    if (!ends_with(pc[i], ".nt")) continue;
    uint64_t got = 0;
    uint8_t *g = e[i].size <= MAX_TEXT ? entry_bytes(&a, &e[i], e[i].size, &got) : NULL;
    if (!g) FAIL("a graph can't be read: %.80s", pc[i]);
    size_t m = 0;
    char *mg = pp_mac_graph((const char *)g, got, &m);
    const int same = mg && m == got && !memcmp(mg, g, m);
    free(g);
    if (!mg) FAIL("no memory");
    if (same) {
      free(mg);
      continue;
    }
    data[i] = (uint8_t *)mg;
    data_n[i] = m;
  }
  // the new list of names
  if (!(list = malloc(list_n + 1))) FAIL("no memory");
  {
    uint64_t o = 0;
    for (uint32_t i = 1; i < n; i++) {
      const size_t l = strlen(mac[i]);
      memcpy(list + o, mac[i], l);
      o += l;
      if (i + 1 < n || newline_end) list[o++] = '\n';
    }
    data[0] = list;
    data_n[0] = o;
    list = NULL;
  }
  // the new entries' blocks, and the table's size
  uint32_t **new_zl = calloc(n, sizeof *new_zl), *new_nb = calloc(n, sizeof *new_nb);
  uint8_t **packed = calloc(n, sizeof *packed);
  uint64_t *packed_n = calloc(n, sizeof *packed_n), blocks = 0;
  out->owned = calloc(n + 1, sizeof *out->owned);
  out->pieces = calloc(n + 1, sizeof *out->pieces);
  int ok = new_zl && new_nb && packed && packed_n && out->owned && out->pieces;
  for (uint32_t i = 0; ok && i < n; i++) {
    if (data[i]) {
      ok = (packed[i] = pack(data[i], data_n[i], bsize, &new_zl[i], &new_nb[i], &packed_n[i])) != NULL;
      blocks += new_nb[i];
    } else {
      blocks += e[i].nblocks;
    }
  }
  const uint64_t new_toclen = HEADER + (uint64_t)n * ENTRY + blocks * w;
  if (ok && new_toclen <= MAX_TOC && (out->toc = calloc(1, new_toclen))) {
    uint8_t *t = out->toc;
    memcpy(t, hd, HEADER);
    put32(t + 12, (uint32_t)new_toclen);
    uint64_t at = new_toclen, z = 0;
    out->pieces[out->npieces++] = (piece){0, (int64_t)new_toclen, out->toc, 0};
    for (uint32_t i = 0; i < n; i++) {
      uint8_t *p = t + HEADER + (uint64_t)i * ENTRY;
      if (i && strcmp(pc[i], mac[i]))
        pp_md5(mac[i], strlen(mac[i]), p);
      else
        memcpy(p, e[i].md5, 16);
      put32(p + 16, (uint32_t)z);
      put40(p + 20, data[i] ? data_n[i] : e[i].size);
      put40(p + 25, at);
      const uint32_t k = data[i] ? new_nb[i] : e[i].nblocks;
      for (uint32_t b = 0; b < k; b++, z++) {
        const uint32_t v = data[i] ? new_zl[i][b] : zl[e[i].zindex + b];
        uint8_t *q = t + HEADER + (uint64_t)n * ENTRY + z * w;
        for (unsigned c = 0; c < w; c++) q[c] = (uint8_t)(v >> (8 * (w - 1 - c)));
      }
      const uint64_t len = data[i] ? packed_n[i] : e[i].stored;
      if (len) {
        out->pieces[out->npieces++] =
            (piece){(int64_t)at, (int64_t)len, data[i] ? packed[i] : NULL, data[i] ? 0 : (int64_t)e[i].offset};
        if (data[i]) out->owned[out->nowned++] = packed[i];
      } else if (data[i]) {
        free(packed[i]);
      }
      if (data[i]) packed[i] = NULL;
      at += len;
    }
    out->size = (int64_t)at;
  } else {
    ok = 0;
  }
  for (uint32_t i = 0; packed && i < n; i++) free(packed[i]);
  for (uint32_t i = 0; new_zl && i < n; i++) free(new_zl[i]);
  free(new_zl);
  free(new_nb);
  free(packed);
  free(packed_n);
  if (!ok) FAIL("no memory");
  goto done;
fail:
  pp_free(out);
  out = NULL;
done:
  for (uint32_t i = 0; i < n; i++) {
    if (mac) free(mac[i]);
    if (data) free(data[i]);
  }
  free(mac);
  free(pc);
  free(data);
  free(data_n);
  free(list);
  free(names);
  free(e);
  free(zl);
  free(toc);
  return out;
}
