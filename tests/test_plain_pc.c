// Plain Packages' PC archives (plain_pc.c, plain_pc_files.c): a plain PC archive read as the Mac archive RS Convert
// makes of it. Synthetic archives, read back by a reader of the test's own; RS Extended Range's Obscura chart, its PC
// archive against RS Convert's Mac one, from $RSXR_FIXTURES or ~/Downloads when both are there (skipped when not);
// and the provider through RS Re-ARMed's file layer (tests/rc_file.c): the listing, the sizes, the reads.
#include <dirent.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <zlib.h>

#include "check.h"
#include "plain_pc.h"
#include "plain_pc_files.h"
#include "rc_file.h"

void rsm_log(const char *fmt, ...) {
  if (!getenv("VERBOSE")) return;
  va_list a;
  va_start(a, fmt);
  vfprintf(stderr, fmt, a);
  va_end(a);
  fputc('\n', stderr);
}

// ---- writing an archive ----------------------------------------------------------------------------------------
typedef struct {
  const char *name;
  const uint8_t *data;
  size_t n;
} file;

static void put32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (24 - 8 * i));
}
static void put40(uint8_t *p, uint64_t v) {
  p[0] = (uint8_t)(v >> 32);
  put32(p + 1, (uint32_t)v);
}
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t be40(const uint8_t *p) { return (uint64_t)p[0] << 32 | be32(p + 1); }

// A PSARC of the files, as the PC tools write one: entry 0 the names, each block compressed unless that doesn't make
// it smaller (a whole block stored as it is has length 0), each MD5 of its name; flags 4 says the table is encrypted
// (it isn't here: only the flag is wanted)
static uint8_t *make_psarc(const char *magic, uint32_t flags, uint32_t bsize, const file *f, int nf, size_t *out_n) {
  const int n = nf + 1;
  size_t names_n = 0;
  for (int i = 0; i < nf; i++) names_n += strlen(f[i].name) + 1;
  char *names = malloc(names_n + 1);
  size_t o = 0;
  for (int i = 0; i < nf; i++) o += (size_t)snprintf(names + o, names_n + 1 - o, "%s%s", f[i].name, i + 1 < nf ? "\n" : "");
  const uint8_t **data = malloc(n * sizeof *data);
  size_t *len = malloc(n * sizeof *len);
  data[0] = (const uint8_t *)names;
  len[0] = o;
  for (int i = 0; i < nf; i++) data[i + 1] = f[i].data, len[i + 1] = f[i].n;
  size_t blocks = 0, cap = 0;
  for (int i = 0; i < n; i++) blocks += (len[i] + bsize - 1) / bsize, cap += len[i] + compressBound(bsize) * 2;
  const size_t toclen = 32 + (size_t)n * 30 + blocks * 2;
  uint8_t *out = calloc(1, toclen + cap);
  memcpy(out, magic, 4);
  out[5] = 1, out[7] = 4;
  memcpy(out + 8, "zlib", 4);
  put32(out + 12, (uint32_t)toclen), put32(out + 16, 30), put32(out + 20, (uint32_t)n), put32(out + 24, bsize);
  put32(out + 28, flags);
  size_t at = toclen, z = 0;
  for (int i = 0; i < n; i++) {
    uint8_t *e = out + 32 + (size_t)i * 30;
    if (i) pp_md5(f[i - 1].name, strlen(f[i - 1].name), e);
    put32(e + 16, (uint32_t)z), put40(e + 20, len[i]), put40(e + 25, at);
    for (size_t b = 0; b * bsize < len[i]; b++, z++) {
      const size_t k = len[i] - b * bsize < bsize ? len[i] - b * bsize : bsize;
      uLongf got = compressBound(k);
      uint32_t zl;
      if (compress2(out + at, &got, data[i] + b * bsize, k, 9) != Z_OK || got >= k) {
        memcpy(out + at, data[i] + b * bsize, k);
        got = k;
        zl = k == bsize ? 0 : (uint32_t)k;
      } else {
        zl = (uint32_t)got;
      }
      uint8_t *q = out + 32 + (size_t)n * 30 + z * 2;
      q[0] = (uint8_t)(zl >> 8), q[1] = (uint8_t)zl;
      at += got;
    }
  }
  free(names);
  free(data);
  free(len);
  *out_n = at;
  return out;
}

// ---- reading one, the test's own way ---------------------------------------------------------------------------
typedef struct {
  int n;
  char magic[5];
  uint32_t flags, bsize, toclen;
  char **names;     // [1..n)
  uint8_t **data;   // each entry's bytes
  size_t *len;
  uint8_t (*md5)[16];
  uint8_t **stored;  // each entry's blocks as stored
  size_t *stored_n;
} parsed;

static int parse(const uint8_t *buf, size_t size, parsed *p) {
  memset(p, 0, sizeof *p);
  if (size < 32) return -1;
  memcpy(p->magic, buf, 4);
  p->toclen = be32(buf + 12), p->n = (int)be32(buf + 20), p->bsize = be32(buf + 24), p->flags = be32(buf + 28);
  if (be32(buf + 16) != 30 || p->toclen > size || p->n < 1) return -1;
  const size_t nb = (p->toclen - 32 - (size_t)p->n * 30) / 2;
  const uint8_t *zt = buf + 32 + (size_t)p->n * 30;
  p->data = calloc(p->n, sizeof *p->data), p->len = calloc(p->n, sizeof *p->len);
  p->md5 = calloc(p->n, sizeof *p->md5), p->names = calloc(p->n, sizeof *p->names);
  p->stored = calloc(p->n, sizeof *p->stored), p->stored_n = calloc(p->n, sizeof *p->stored_n);
  for (int i = 0; i < p->n; i++) {
    const uint8_t *e = buf + 32 + (size_t)i * 30;
    memcpy(p->md5[i], e, 16);
    const uint32_t z0 = be32(e + 16);
    const uint64_t len = be40(e + 20), off = be40(e + 25);
    p->len[i] = len;
    p->data[i] = malloc(len + 1);
    uint64_t done = 0, at = off;
    for (uint32_t z = z0; done < len; z++) {
      if (z >= nb) return -1;
      const uint32_t zl = (uint32_t)zt[2 * z] << 8 | zt[2 * z + 1];
      const uint64_t sl = zl ? zl : p->bsize, want = len - done < p->bsize ? len - done : p->bsize;
      if (at + sl > size) return -1;
      uLongf got = want;
      if (!(zl && buf[at] == 0x78 && uncompress(p->data[i] + done, &got, buf + at, sl) == Z_OK && got == want)) {
        if (sl != want) return -1;
        memcpy(p->data[i] + done, buf + at, want);
      }
      done += want, at += sl;
    }
    p->data[i][len] = 0;
    p->stored_n[i] = at - off;
    p->stored[i] = malloc(at - off + 1);
    memcpy(p->stored[i], buf + off, at - off);
  }
  char *s = (char *)p->data[0];
  for (int i = 1; i < p->n; i++) {
    char *nl = strchr(s, '\n');
    if (nl) *nl = 0;
    p->names[i] = strdup(s);
    s = nl ? nl + 1 : s + strlen(s);
  }
  return 0;
}

static void unparse(parsed *p) {
  for (int i = 0; i < p->n && p->data; i++) {
    free(p->data[i]);
    free(p->stored[i]);
    free(p->names[i]);
  }
  free(p->data), free(p->len), free(p->md5), free(p->names), free(p->stored), free(p->stored_n);
}

static uint8_t *slurp(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  const long l = ftell(f);
  fseek(f, 0, SEEK_SET);
  uint8_t *b = malloc(l > 0 ? (size_t)l : 1);
  *n = fread(b, 1, (size_t)l, f);
  fclose(f);
  return b;
}

static void spit(const char *path, const uint8_t *b, size_t n) {
  FILE *f = fopen(path, "wb");
  fwrite(b, 1, n, f);
  fclose(f);
}

// The whole of a built archive, read in pieces of odd sizes
static uint8_t *read_all(const pp_archive *a, int fd) {
  const int64_t size = pp_size(a);
  uint8_t *out = malloc((size_t)size + 1);
  static const uint64_t steps[] = {1, 7, 31, 4096, 65537, 333};
  int64_t off = 0;
  for (int s = 0; off < size; s++) {
    const int64_t r = pp_read(a, fd, out + off, steps[s % 6], off);
    if (r <= 0) {
      free(out);
      return NULL;
    }
    off += r;
  }
  return out;
}

// ---- the parts -------------------------------------------------------------------------------------------------
static void hex(const uint8_t *m, char *out) {
  for (int i = 0; i < 16; i++) snprintf(out + 2 * i, 3, "%02x", m[i]);
}

static void test_md5(void) {
  static const struct {
    const char *in, *out;
  } V[] = {{"", "d41d8cd98f00b204e9800998ecf8427e"},
           {"a", "0cc175b9c0f1b6a831c399e269772661"},
           {"abc", "900150983cd24fb0d6963f7d28e17f72"},
           {"message digest", "f96b697d7cb7938d525a2f31aaf161d0"},
           {"abcdefghijklmnopqrstuvwxyz", "c3fcd3d76192e4007dfb496cca67e13b"},
           {"12345678901234567890123456789012345678901234567890123456789012345678901234567890",
            "57edf4a22be3c955ac49da2e2107b67a"}};
  for (size_t i = 0; i < sizeof V / sizeof *V; i++) {
    uint8_t m[16];
    char h[33];
    pp_md5(V[i].in, strlen(V[i].in), m);
    hex(m, h);
    CHECK(!strcmp(h, V[i].out));
  }
}

static void test_names(void) {
  char out[64];
  CHECK(pp_mac_name("songs/bin/generic/x_lead.sng", out, sizeof out) == 1 && !strcmp(out, "songs/bin/macos/x_lead.sng"));
  CHECK(pp_mac_name("audio/windows/1.wem", out, sizeof out) == 1 && !strcmp(out, "audio/mac/1.wem"));
  CHECK(pp_mac_name("manifests/songs_dlc_x/x.json", out, sizeof out) == 0 && !strcmp(out, "manifests/songs_dlc_x/x.json"));
  CHECK(pp_mac_name("songs/bin/genericx/a", out, sizeof out) == 0);
  CHECK(pp_mac_name("songs/bin/generic/a_very_long_name_indeed_longer_than_the_buffer_given.sng", out, 16) == -1);
  const char *g = "<u> <t> \"dx9\".\n<u> <c> \"/audio/windows\".\n<u> <r> \"/songs/bin/generic/x.sng\".\n<u> <n> \"dx9x\".";
  size_t n = 0;
  char *m = pp_mac_graph(g, strlen(g), &n);
  const char *want = "<u> <t> \"macos\".\n<u> <c> \"/audio/mac\".\n<u> <r> \"/songs/bin/macos/x.sng\".\n<u> <n> \"dx9x\".";
  CHECK(m && n == strlen(want) && !memcmp(m, want, n));
  free(m);
}

// The synthetic song: a chart over several blocks, a sound that doesn't compress (whole blocks stored as they are,
// and a last one shorter), the graph, an empty file
typedef struct {
  uint8_t sng[3000], wem[5000];
  char nt[4000], xml[200];
  file f[6];
} song;

static void make_song(song *s, uint32_t sng_flags) {
  memset(s, 0, sizeof *s);
  s->sng[0] = 0x4a, s->sng[4] = (uint8_t)sng_flags;
  for (size_t i = 8; i < sizeof s->sng; i++) s->sng[i] = (uint8_t)(i % 13);
  uint32_t x = 12345;
  for (size_t i = 0; i < sizeof s->wem; i++) x = x * 1103515245 + 12345, s->wem[i] = (uint8_t)(x >> 16);
  size_t o = 0;
  while (o + 200 < sizeof s->nt)
    o += (size_t)snprintf(s->nt + o, sizeof s->nt - o,
                          "<urn:uuid:%zu> <http://emergent.net/aweb/1.0/tag> \"dx9\".\n"
                          "<urn:uuid:%zu> <http://emergent.net/aweb/1.0/relpath> \"/songs/bin/generic/x_lead.sng\".\n",
                          o, o);
  snprintf(s->xml, sizeof s->xml, "<showlights count=\"0\" />");
  s->f[0] = (file){"songs/bin/generic/x_lead.sng", s->sng, sizeof s->sng};
  s->f[1] = (file){"songs/arr/x_showlights.xml", (const uint8_t *)s->xml, strlen(s->xml)};
  s->f[2] = (file){"x_aggregategraph.nt", (const uint8_t *)s->nt, strlen(s->nt)};
  s->f[3] = (file){"audio/windows/123.wem", s->wem, sizeof s->wem};
  s->f[4] = (file){"toolkit.version", (const uint8_t *)"", 0};
  s->f[5] = (file){"manifests/songs_dlc_x/x_lead.json", (const uint8_t *)"{\"Entries\":{}}", 14};
}

static char g_tmp[512];

static void test_synthetic(void) {
  song s;
  make_song(&s, 1);
  size_t n = 0;
  uint8_t *pc = make_psarc("PSXR", 0, 1024, s.f, 6, &n);
  char path[600];
  snprintf(path, sizeof path, "%s/syn_p.psarc", g_tmp);
  spit(path, pc, n);
  CHECK(pp_probe(pc, n) == PP_PLAIN);
  const int fd = open(path, O_RDONLY);
  char why[200];
  pp_archive *a = pp_build(fd, why, sizeof why);
  CHECK(a != NULL);
  if (!a) {
    fprintf(stderr, "build: %s\n", why);
    close(fd);
    free(pc);
    return;
  }
  CHECK(pp_moved(a) == 2);
  uint8_t *mac = read_all(a, fd);
  CHECK(mac != NULL);
  uint8_t one[4];
  CHECK(pp_read(a, fd, one, 4, pp_size(a)) == 0);
  CHECK(pp_read(a, fd, one, 4, pp_size(a) - 1) == 1);
  CHECK(pp_read(a, fd, one, 4, -1) < 0);
  parsed p, q;
  CHECK(mac && parse(mac, (size_t)pp_size(a), &p) == 0);
  CHECK(parse(pc, n, &q) == 0);
  CHECK(!strcmp(p.magic, "PSXR") && p.flags == 0 && p.n == 7 && p.bsize == 1024);
  static const char *const want[] = {NULL, "songs/bin/macos/x_lead.sng", "songs/arr/x_showlights.xml", "x_aggregategraph.nt",
                                     "audio/mac/123.wem", "toolkit.version", "manifests/songs_dlc_x/x_lead.json"};
  for (int i = 1; i < 7 && p.n == 7; i++) {
    uint8_t m[16];
    pp_md5(want[i], strlen(want[i]), m);
    CHECK(!strcmp(p.names[i], want[i]));
    CHECK(!memcmp(p.md5[i], m, 16));
    if (i == 3) {
      size_t gn = 0;
      char *g = pp_mac_graph(s.nt, strlen(s.nt), &gn);
      CHECK(p.len[i] == gn && !memcmp(p.data[i], g, gn) && strstr((char *)p.data[i], "\"/songs/bin/macos/x_lead.sng\""));
      free(g);
    } else {
      // the same bytes, and the same blocks: copied as they are
      CHECK(p.len[i] == q.len[i] && !memcmp(p.data[i], q.data[i], p.len[i]));
      CHECK(p.stored_n[i] == q.stored_n[i] && !memcmp(p.stored[i], q.stored[i], p.stored_n[i]));
    }
  }
  unparse(&p);
  unparse(&q);
  free(mac);
  pp_free(a);
  close(fd);
  free(pc);

  // the table encrypted (only its flag here), a chart encrypted, not an archive, cut short
  pc = make_psarc("PSAR", 4, 1024, s.f, 6, &n);
  CHECK(pp_probe(pc, n) == PP_ENCRYPTED);
  spit(path, pc, n);
  int f2 = open(path, O_RDONLY);
  CHECK(!pp_build(f2, why, sizeof why) && strstr(why, "encrypted"));
  close(f2);
  free(pc);
  make_song(&s, 3);
  pc = make_psarc("PSAR", 0, 1024, s.f, 6, &n);
  spit(path, pc, n);
  f2 = open(path, O_RDONLY);
  CHECK(!pp_build(f2, why, sizeof why) && !strcmp(why, "its charts are encrypted"));
  close(f2);
  make_song(&s, 1);
  free(pc);
  pc = make_psarc("PSAR", 0, 1024, s.f, 6, &n);
  spit(path, pc, n - 100);
  f2 = open(path, O_RDONLY);
  CHECK(!pp_build(f2, why, sizeof why) && strstr(why, "past the end"));
  close(f2);
  CHECK(pp_probe((const uint8_t *)"not an archive at all, not even close", 37) == PP_NOT_PSARC);
  free(pc);
  unlink(path);
}

// RS Extended Range's chart: its PC archive made a Mac one here, and RS Convert's of the same
static void test_fixture(void) {
  const char *dir = getenv("RSXR_FIXTURES");
  char home[600], p_path[800], m_path[800];
  if (!dir) {
    snprintf(home, sizeof home, "%s/Downloads", getenv("HOME") ? getenv("HOME") : ".");
    dir = home;
  }
  snprintf(p_path, sizeof p_path, "%s/Obscura_Ode-to-the-Sun_squirrel_7_v1_rsxr_p.psarc", dir);
  snprintf(m_path, sizeof m_path, "%s/Obscura_Ode-to-the-Sun_squirrel_7_v1_rsxr_m.psarc", dir);
  size_t mn = 0;
  uint8_t *rsc = slurp(m_path, &mn);
  const int fd = open(p_path, O_RDONLY);
  if (!rsc || fd < 0) {
    printf("plain PC archives: RS Extended Range's Obscura chart (_rsxr_p and RS Convert's _rsxr_m) not found: skipped\n");
    free(rsc);
    if (fd >= 0) close(fd);
    return;
  }
  char why[200];
  pp_archive *a = pp_build(fd, why, sizeof why);
  CHECK(a != NULL);
  uint8_t *mine = a ? read_all(a, fd) : NULL;
  parsed p, q;
  CHECK(mine && parse(mine, (size_t)pp_size(a), &p) == 0);
  CHECK(parse(rsc, mn, &q) == 0);
  CHECK(p.n == q.n && !strcmp(p.magic, q.magic) && p.flags == q.flags && p.bsize == q.bsize);
  int same_names = 1, same_md5 = 1, same_data = 1, same_blocks = 1;
  for (int i = 0; i < p.n && p.n == q.n; i++) {
    if (i && strcmp(p.names[i], q.names[i])) same_names = 0;
    if (memcmp(p.md5[i], q.md5[i], 16)) same_md5 = 0;
    if (p.len[i] != q.len[i] || memcmp(p.data[i], q.data[i], p.len[i])) same_data = 0;
    // the files RS Convert didn't change are the same blocks too
    if (i && !strstr(p.names[i], ".nt") && (p.stored_n[i] != q.stored_n[i] || memcmp(p.stored[i], q.stored[i], p.stored_n[i])))
      same_blocks = 0;
  }
  CHECK(same_names && same_md5 && same_data && same_blocks);
  printf("plain PC archives: the Obscura chart's PC archive read as a Mac one: %d files as RS Convert's (%lld bytes, its %zu)\n",
         p.n - 1, (long long)(a ? pp_size(a) : 0), mn);
  unparse(&p);
  unparse(&q);
  free(mine);
  pp_free(a);
  close(fd);
  free(rsc);
}

// ---- the provider in a folder ----------------------------------------------------------------------------------
#ifndef NO_LAYER
// Through RS Re-ARMed's file layer (tests/rc_file.c, the Mac's)
#define provide rc_file_provide
static int listed(const char *dir, const char *name) {
  DIR *d = rc_file_opendir(dir);
  int n = 0;
  for (struct dirent *e; d && (e = rc_file_readdir(d));) n += !strcmp(e->d_name, name);
  if (d) rc_file_closedir(d);
  return n;
}
static int layer_stat(const char *path, struct stat *st) { return rc_file_stat(path, st); }
static int64_t layer_read(const char *path, uint8_t *buf, int64_t cap) {
  const int fd = rc_file_open(path, O_RDONLY);
  if (fd < 0) return -1;
  int64_t off = 0;
  for (ssize_t r; off < cap && (r = rc_file_pread(fd, buf + off, 5000, off)) > 0;) off += r;
  rc_file_close(fd);
  return off;
}
#else
// Called as the layer calls it (tests/rc_file.c is the Mac's, not built on Linux): a folder's names are the added ones
// it hasn't in any case, then its own but the hidden ones
static rc_file_provider g_p;
static int provide(const rc_file_provider *p) {
  g_p = *p;
  return 0;
}
typedef struct {
  const char *dir, *name;
  int n;
} wanted;
static int real_has(const char *dir, const char *name) {
  DIR *d = opendir(dir);
  int has = 0;
  for (struct dirent *e; d && !has && (e = readdir(d));) has = !strcasecmp(e->d_name, name);
  if (d) closedir(d);
  return has;
}
static void count_added(void *ctx, const char *added) {
  wanted *w = ctx;
  if (!strcmp(added, w->name) && !real_has(w->dir, added)) w->n++;
}
static int listed(const char *dir, const char *name) {
  wanted w = {dir, name, 0};
  g_p.list(g_p.user, dir, count_added, &w);
  DIR *d = opendir(dir);
  int n = 0;
  for (struct dirent *e; d && (e = readdir(d));) n += !strcmp(e->d_name, name) && !g_p.hide(g_p.user, dir, e->d_name);
  if (d) closedir(d);
  return n + w.n;
}
static int layer_stat(const char *path, struct stat *st) {
  rc_file_info i;
  if (!g_p.stat(g_p.user, path, &i)) return stat(path, st);
  memset(st, 0, sizeof *st);
  st->st_size = i.size;
  st->st_mtime = i.mtime;
  return 0;
}
static int64_t layer_read(const char *path, uint8_t *buf, int64_t cap) {
  rc_file_info i;
  void *f = g_p.open(g_p.user, path, &i);
  if (!f) return -1;
  int64_t off = 0;
  for (int64_t r; off < cap && (r = g_p.read(g_p.user, f, buf + off, 5000, off)) > 0;) off += r;
  g_p.close(g_p.user, f);
  return off;
}
#endif

static void test_provider(void) {
  char dir[600], path[800], other[800];
  snprintf(dir, sizeof dir, "%s/dlc", g_tmp);
  mkdir(dir, 0755);
  song s;
  make_song(&s, 1);
  size_t n = 0;
  uint8_t *plain = make_psarc("PSXR", 0, 1024, s.f, 6, &n);
  size_t en = 0;
  uint8_t *enc = make_psarc("PSAR", 4, 1024, s.f, 6, &en);
  snprintf(path, sizeof path, "%s/Song_A_p.psarc", dir);
  spit(path, plain, n);
  snprintf(path, sizeof path, "%s/Song_B_p.psarc", dir);
  spit(path, enc, en);
  snprintf(path, sizeof path, "%s/Song_C_p.psarc", dir);
  spit(path, plain, n);
  snprintf(path, sizeof path, "%s/song_c_m.psarc", dir);
  spit(path, (const uint8_t *)"a real Mac archive", 18);
  CHECK(plain_pc_provide(provide) == 0);

  CHECK(listed(dir, "Song_A_m.psarc") == 1 && listed(dir, "Song_A_p.psarc") == 0);  // served, and the PC one hidden
  CHECK(listed(dir, "Song_B_p.psarc") == 1 && listed(dir, "Song_B_m.psarc") == 0);  // encrypted: as it is
  CHECK(listed(dir, "song_c_m.psarc") == 1 && listed(dir, "Song_C_m.psarc") == 0 && listed(dir, "Song_C_p.psarc") == 1);

  // the game's spelling: lower case
  snprintf(path, sizeof path, "%s/Song_A_p.psarc", dir);
  const int pfd = open(path, O_RDONLY);
  char why[200];
  pp_archive *a = pp_build(pfd, why, sizeof why);
  uint8_t *want = a ? read_all(a, pfd) : NULL;
  struct stat pst, st;
  stat(path, &pst);
  snprintf(path, sizeof path, "%s/song_a_m.psarc", dir);
  CHECK(layer_stat(path, &st) == 0 && a && st.st_size == pp_size(a) && st.st_mtime == pst.st_mtime);
  if (a) {
    uint8_t *got = malloc((size_t)pp_size(a));
    const int64_t r = layer_read(path, got, pp_size(a));
    CHECK(r == pp_size(a) && !memcmp(got, want, (size_t)r));
    free(got);
  }
  snprintf(path, sizeof path, "%s/song_b_m.psarc", dir);
  CHECK(layer_stat(path, &st) != 0);
  snprintf(other, sizeof other, "%s/song_c_m.psarc", dir);  // the real one
  CHECK(layer_stat(other, &st) == 0 && st.st_size == 18);

  // the PC archive changed: read again
  s.xml[0] = 0;
  s.f[1].n = 0;
  size_t n2 = 0;
  uint8_t *plain2 = make_psarc("PSXR", 0, 1024, s.f, 6, &n2);
  snprintf(path, sizeof path, "%s/Song_A_p.psarc", dir);
  spit(path, plain2, n2);
  struct timeval later[2] = {{pst.st_mtime + 10, 0}, {pst.st_mtime + 10, 0}};
  utimes(path, later);
  snprintf(path, sizeof path, "%s/song_a_m.psarc", dir);
  CHECK(layer_stat(path, &st) == 0 && a && st.st_size != pp_size(a) && st.st_mtime == pst.st_mtime + 10);

  // asked for before any listing: found in its folder, in any case
  char dir2[600];
  snprintf(dir2, sizeof dir2, "%s/dlc2", g_tmp);
  mkdir(dir2, 0755);
  snprintf(path, sizeof path, "%s/Fresh_P.PSARC", dir2);
  spit(path, plain, n);
  snprintf(path, sizeof path, "%s/fresh_m.psarc", dir2);
  CHECK(layer_stat(path, &st) == 0 && a && st.st_size == pp_size(a));
  CHECK(listed(dir2, "Fresh_M.PSARC") == 1 && listed(dir2, "Fresh_P.PSARC") == 0);

  pp_free(a);
  free(want);
  close(pfd);
  free(plain);
  free(plain2);
  free(enc);
}

int main(void) {
  snprintf(g_tmp, sizeof g_tmp, "%s/rsm-plain-pc-XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
  if (!mkdtemp(g_tmp)) return 1;
  test_md5();
  test_names();
  test_synthetic();
  test_fixture();
  test_provider();
  char cmd[700];
  snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_tmp);
  if (system(cmd)) fprintf(stderr, "could not remove %s\n", g_tmp);
  return check_done("plain PC archives");
}
