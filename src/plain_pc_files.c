// Plain Packages' PC archives served as Mac ones. See plain_pc_files.h.
//
// The provider's own file calls are the system's: what it reads is the real folder and the real PC archive. A path
// the layer asks about is the host's, in the game's spelling (on Linux the folders found in their real case, a name
// that isn't there as the game wrote it), so the archives are known by their Mac path in lower case.
#include "plain_pc_files.h"

#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "plain_pc.h"

void rsm_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define LOG_MAX 200
#define BUCKETS 4096
#define SUFFIX 8  // "_p.psarc"

// The Mac archive made of a PC one: the table's, and each open file's
typedef struct built {
  pp_archive *a;
  char *path;  // the PC archive's
  int refs;
} built;

// A PC archive the folders have shown, by its Mac path in lower case
typedef struct pc {
  struct pc *next;
  char *key, *path;
  int64_t size, mtime;  // the PC archive's when it was read
  int shadowed;         // a real Mac archive of the name is there
  built *b;             // NULL: not served
} pc;

static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static pc *g_table[BUCKETS];
static int g_logs;

static void plog(const char *what, const char *path, const char *why) {
  if (__atomic_add_fetch(&g_logs, 1, __ATOMIC_RELAXED) > LOG_MAX) return;
  const char *slash = strrchr(path, '/');
  rsm_log("plain packages: %s %s%s%s", slash ? slash + 1 : path, what, why ? ": " : "", why ? why : "");
}

static int ends_with(const char *s, size_t n, const char *tail) {
  const size_t t = strlen(tail);
  return n > t && !strcasecmp(s + n - t, tail);
}

static unsigned hash(const char *s) {
  uint32_t h = 2166136261u;
  for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
  return h % BUCKETS;
}

static void lower(char *s) {
  for (; *s; s++) *s = (char)tolower((unsigned char)*s);
}

// The Mac name of a PC one (X_p.psarc: X_m.psarc, the letter in the PC one's case)
static void mac_of(const char *name, char *out, size_t n) {
  snprintf(out, n, "%s", name);
  const size_t l = strlen(out);
  if (l > SUFFIX) out[l - 7] = out[l - 7] == 'P' ? 'M' : 'm';
}

static void unref(built *b) {  // with g_mu held
  if (b && !--b->refs) {
    pp_free(b->a);
    free(b->path);
    free(b);
  }
}

static pc *find(const char *key) {
  for (pc *p = g_table[hash(key)]; p; p = p->next)
    if (!strcmp(p->key, key)) return p;
  return NULL;
}

// The PC archive at path, as the Mac archive key: read now unless it was, with this size and date. With g_mu held.
static pc *note(const char *key, const char *path, const struct stat *st) {
  pc *p = find(key);
  if (p && p->size == (int64_t)st->st_size && p->mtime == (int64_t)st->st_mtime && !strcmp(p->path, path)) return p;
  if (!p) {
    if (!(p = calloc(1, sizeof *p)) || !(p->key = strdup(key))) {
      free(p);
      return NULL;
    }
    const unsigned h = hash(key);
    p->next = g_table[h];
    g_table[h] = p;
  }
  char *copy = strdup(path);
  if (!copy) return NULL;
  free(p->path);
  p->path = copy;
  p->size = (int64_t)st->st_size;
  p->mtime = (int64_t)st->st_mtime;
  unref(p->b);
  p->b = NULL;
  const int fd = open(path, O_RDONLY | O_CLOEXEC);
  uint8_t h[32];
  if (fd < 0 || pread(fd, h, sizeof h, 0) != (ssize_t)sizeof h || pp_probe(h, sizeof h) != PP_PLAIN) {
    if (fd >= 0) close(fd);
    return p;  // not a plain archive: an encrypted PC one, as most are
  }
  char why[200];
  pp_archive *a = pp_build(fd, why, sizeof why);
  close(fd);
  built *b = a ? calloc(1, sizeof *b) : NULL;
  if (b && (b->path = strdup(path))) {
    b->a = a;
    b->refs = 1;
    p->b = b;
    plog("is read as a Mac archive", path, NULL);
  } else {
    free(b);
    pp_free(a);
    plog("is left as it is", path, a ? "no memory" : why);
  }
  return p;
}

// ---- the provider ----------------------------------------------------------------------------------------------
typedef struct {
  char **v;
  size_t n, cap;
} names;

static int push(names *s, const char *name) {
  if (s->n == s->cap) {
    const size_t cap = s->cap ? 2 * s->cap : 64;
    char **v = realloc(s->v, cap * sizeof *v);
    if (!v) return -1;
    s->v = v;
    s->cap = cap;
  }
  return (s->v[s->n] = strdup(name)) ? (int)s->n++ : -1;
}

static void clear(names *s) {
  for (size_t i = 0; i < s->n; i++) free(s->v[i]);
  free(s->v);
}

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void pc_list(void *user, const char *dir, rc_file_add add, void *ctx) {
  DIR *d = opendir(dir);
  if (!d) return;
  names macs = {0}, pcs = {0};  // the Mac archives' names in lower case; the PC archives' as they are
  for (struct dirent *e; (e = readdir(d));) {
    const size_t l = strlen(e->d_name);
    if (ends_with(e->d_name, l, "_p.psarc")) {
      push(&pcs, e->d_name);
    } else if (ends_with(e->d_name, l, "_m.psarc") && push(&macs, e->d_name) >= 0) {
      lower(macs.v[macs.n - 1]);
    }
  }
  closedir(d);
  qsort(macs.v, macs.n, sizeof *macs.v, by_name);
  for (size_t i = 0; i < pcs.n; i++) {
    char mac[NAME_MAX + 1], low[NAME_MAX + 1], key[PATH_MAX], path[PATH_MAX];
    mac_of(pcs.v[i], mac, sizeof mac);
    snprintf(low, sizeof low, "%s", mac);
    lower(low);
    const char *lp = low;
    const int real = bsearch(&lp, macs.v, macs.n, sizeof *macs.v, by_name) != NULL;
    const int kw = snprintf(key, sizeof key, "%s/%s", dir, low), pw = snprintf(path, sizeof path, "%s/%s", dir, pcs.v[i]);
    if (kw < 0 || kw >= (int)sizeof key || pw < 0 || pw >= (int)sizeof path) continue;
    lower(key);
    struct stat st;
    int served = 0;
    pthread_mutex_lock(&g_mu);
    pc *p = find(key);
    if (real) {
      if (p) p->shadowed = 1;
    } else if (!stat(path, &st) && S_ISREG(st.st_mode) && (p = note(key, path, &st))) {
      p->shadowed = 0;
      served = p->b != NULL;
    }
    pthread_mutex_unlock(&g_mu);
    if (served) add(ctx, mac);
  }
  clear(&macs);
  clear(&pcs);
}

static int pc_hide(void *user, const char *dir, const char *name) {
  const size_t l = strlen(name);
  if (!ends_with(name, l, "_p.psarc")) return 0;
  char mac[NAME_MAX + 1], key[PATH_MAX], path[PATH_MAX];
  mac_of(name, mac, sizeof mac);
  const int kw = snprintf(key, sizeof key, "%s/%s", dir, mac), pw = snprintf(path, sizeof path, "%s/%s", dir, name);
  if (kw < 0 || kw >= (int)sizeof key || pw < 0 || pw >= (int)sizeof path) return 0;
  lower(key);
  pthread_mutex_lock(&g_mu);
  const pc *p = find(key);
  const int hidden = p && p->b && !p->shadowed && !strcmp(p->path, path);
  pthread_mutex_unlock(&g_mu);
  return hidden;
}

// The PC archive of a Mac name with no file, found in its folder in any letter case: its path in out, or 0
static int pc_path_of(const char *path, char *out, size_t n) {
  const char *slash = strrchr(path, '/');
  if (!slash || slash == path) return 0;
  char dir[PATH_MAX], want[NAME_MAX + 1];
  const size_t dl = (size_t)(slash - path);
  if (dl >= sizeof dir) return 0;
  memcpy(dir, path, dl);
  dir[dl] = 0;
  snprintf(want, sizeof want, "%s", slash + 1);
  const size_t wl = strlen(want);
  want[wl - 7] = want[wl - 7] == 'M' ? 'P' : 'p';
  struct stat st;
  int w = snprintf(out, n, "%s/%s", dir, want);
  if (w > 0 && (size_t)w < n && !stat(out, &st)) return 1;
  DIR *d = opendir(dir);
  int found = 0;
  for (struct dirent *e; d && !found && (e = readdir(d));)
    if (!strcasecmp(e->d_name, want)) {
      w = snprintf(out, n, "%s/%s", dir, e->d_name);
      found = w > 0 && (size_t)w < n;
    }
  if (d) closedir(d);
  return found;
}

// The Mac archive a path names, with a reference taken, and the PC archive's date; or NULL: not one of these
static built *serve(const char *path, int64_t *mtime) {
  const size_t l = strlen(path);
  if (!ends_with(path, l, "_m.psarc") || l >= PATH_MAX) return NULL;
  struct stat st;
  if (!stat(path, &st)) return NULL;  // a real Mac archive: the system's
  char key[PATH_MAX], pc_path[PATH_MAX];
  memcpy(key, path, l + 1);
  lower(key);
  pthread_mutex_lock(&g_mu);
  const pc *p = find(key);
  const int known = p && p->path && snprintf(pc_path, sizeof pc_path, "%s", p->path) < (int)sizeof pc_path;
  pthread_mutex_unlock(&g_mu);
  if (!known && !pc_path_of(path, pc_path, sizeof pc_path)) return NULL;
  if (stat(pc_path, &st) || !S_ISREG(st.st_mode)) return NULL;
  built *b = NULL;
  pthread_mutex_lock(&g_mu);
  pc *q = note(key, pc_path, &st);
  if (q && q->b) {
    q->shadowed = 0;
    b = q->b;
    b->refs++;
    *mtime = q->mtime;
  }
  pthread_mutex_unlock(&g_mu);
  return b;
}

static void release(built *b) {
  pthread_mutex_lock(&g_mu);
  unref(b);
  pthread_mutex_unlock(&g_mu);
}

static int pc_stat(void *user, const char *path, rc_file_info *info) {
  int64_t mtime = 0;
  built *b = serve(path, &mtime);
  if (!b) return 0;
  info->size = pp_size(b->a);
  info->mtime = mtime;
  release(b);
  return 1;
}

typedef struct {
  built *b;
  int fd;
} handle;

static void *pc_open(void *user, const char *path, rc_file_info *info) {
  int64_t mtime = 0;
  built *b = serve(path, &mtime);
  if (!b) return NULL;
  handle *h = malloc(sizeof *h);
  if (h && (h->fd = open(b->path, O_RDONLY | O_CLOEXEC)) >= 0) {
    h->b = b;
    info->size = pp_size(b->a);
    info->mtime = mtime;
    return h;
  }
  free(h);
  release(b);
  return NULL;
}

static int64_t pc_read(void *user, void *file, void *buf, uint64_t n, int64_t off) {
  const handle *h = file;
  return pp_read(h->b->a, h->fd, buf, n, off);
}

static void pc_close(void *user, void *file) {
  handle *h = file;
  close(h->fd);
  release(h->b);
  free(h);
}

int plain_pc_provide(int (*provide)(const rc_file_provider *)) {
  static const rc_file_provider p = {
      .open = pc_open, .read = pc_read, .close = pc_close, .stat = pc_stat, .list = pc_list, .hide = pc_hide};
  return provide(&p);
}
