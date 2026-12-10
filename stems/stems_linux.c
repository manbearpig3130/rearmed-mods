// rs-stems on Linux (stems_platform.h): htdemucs_6s's network in ONNX Runtime on the CPU, or on a GPU where gpu/ has
// what it takes (for an NVIDIA GPU, ONNX Runtime's GPU package; for another, its WebGPU plugin, through Vulkan) (the
// model exported by stems/convert/export_onnx.py, libonnxruntime.so.1 beside the helper), the cache in Opus
// (libopus.so.0, the system's, looked for when the cache is first written or read: without it songs are separated each
// time), the helper's threads at the scheduler's idle priority, and no network: a seccomp filter refuses every socket
// that isn't local, in the place of the Mac's libnetguard.dylib, which the game hands the helper there.
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <time.h>
#include <unistd.h>

#include <onnxruntime_c_api.h>

#include "../src/stems_env.h"
#include "stems_dsp.h"
#include "stems_platform.h"

#define FAIL(...)                       \
  do {                                  \
    snprintf(err, errlen, __VA_ARGS__); \
    return -1;                          \
  } while (0)

const char MODEL_NAME[] = "htdemucs_6s.onnx";
const char CACHE_EXT[] = ".opus";

// ------------------------------------------------------------------------------------------------
// The process: no network, and out of the game's way
// ------------------------------------------------------------------------------------------------
// socket() for anything but AF_UNIX refused (EACCES), io_uring (which can open sockets) not there, on x86-64; the
// filter holds for every thread and for anything the helper runs
static void no_network(void) {
#if defined(__x86_64__)
  struct sock_filter f[] = {
      BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
      BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_X86_64, 1, 0),
      BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | EACCES),  // another ABI: nothing of it
      BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
      BPF_JUMP(BPF_JMP | BPF_JGE | BPF_K, 0x40000000, 0, 1),  // x32's numbers
      BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | EACCES),
      BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_io_uring_setup, 0, 1),
      BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | ENOSYS),
      BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_socket, 0, 3),
      BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, args[0])),
      BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AF_UNIX, 1, 0),
      BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | EACCES),
      BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
  };
  struct sock_fprog prog = {(unsigned short)(sizeof f / sizeof *f), f};
  if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) || prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog))
    fprintf(stderr, "rs-stems: the network can't be shut off (%s)\n", strerror(errno));
#endif
}

static pid_t g_game;  // the parent while serving (the game), else 0: platform_separating
static int g_gpu;     // the model's on the GPU, and the CPUs aren't the helper's to share: platform_separating

void platform_init(int serving) {
  // ONNX Runtime has Microsoft's telemetry on by default: a device ID and a queue of events under
  // ~/.cache/Microsoft/DeveloperTools, sent over HTTPS. Off before anything of it runs (and before any thread, as
  // setenv must be); the network guard would only stop the sending, not the files.
  setenv("ORT_DISABLE_TELEMETRY", "1", 1);
  // None of Vulkan's layers for a window or its frames (MangoHud's, OBS's: ../src/stems_env.h), however the helper
  // was started: the game's mod leaves them out, but the environment of gpu.sh's check, install.sh's or a terminal may
  // have one on (MANGOHUD=1 set for every program) or name one to load (VK_INSTANCE_LAYERS, which loads it with its
  // switch set all the same). Each layer's variable goes and its switch to turn it off is set, and the variables that
  // name layers go, as in the environment the mod gives the helper; here before any thread, and before Vulkan, which
  // reads them, is first opened.
  stems_layers_off();
  no_network();
  // serving, every thread the helper starts from here on (they take it from this one) only gets a CPU that nothing
  // else wants: the game's threads always go first
  if (serving) {
    struct sched_param p = {0};
    if (sched_setscheduler(0, SCHED_IDLE, &p)) setpriority(PRIO_PROCESS, 0, 19);
    g_game = getppid();  // the game, which started the helper (platform_separating)
  }
}

void platform_thread_attr(void *attr) { (void)attr; }

// ------------------------------------------------------------------------------------------------
// Apart from the game: cores of its own while a song is separated
// ------------------------------------------------------------------------------------------------
// The game's sound is made on real-time threads (PipeWire's data loops, the game's render in the output's callback).
// The idle priority gives them any CPU the moment they want it, but not the rest of a core: a helper thread on the
// core's other hyperthread, or on the same core's caches, slowed them so that the whole sound dropped out every 8 s or
// so, and the game took a third more CPU time for the same work (a 6-core APU, two cache groups, the helper's 4 threads
// on any CPU). Kept to one cache group, with the game's real-time threads on the other, it dropped out no more and
// separated as fast. So while it separates, the helper keeps to whole cores of its own: the last cache group where
// the CPU has two or more (an L3 each), else the upper half of the cores (on a CPU of performance and efficiency cores,
// the efficiency cores); and keeps the game's real-time threads (its parent's, with SCHED_FIFO or SCHED_RR) on the
// others, looked at again every 2 s for new ones (an input opened). When the song is done they all have their CPUs
// back. The sound server's own threads are left alone: their part of each period is a small one. With the model on the
// GPU, none of it: the helper's threads have little to do but wait for it. RS_STEMS_APART=0: as before.
#define MAX_APART 256
static pthread_mutex_t g_apart_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_apart;             // separating, with the CPUs split
static double g_apart_at;       // when the threads were last looked at
static cpu_set_t g_mine, g_theirs, g_own_before;
static struct {
  pid_t tid;
  cpu_set_t before;
} g_moved[MAX_APART];
static int g_nmoved;

static double mono(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + t.tv_nsec * 1e-9;
}

// A CPU list from sysfs ("0-2,6-8") into set; 0 when it read one
static int cpu_list(const char *path, cpu_set_t *set) {
  CPU_ZERO(set);
  FILE *f = fopen(path, "r");
  if (!f) return -1;
  char s[1024];
  int ok = fgets(s, sizeof s, f) != NULL;
  fclose(f);
  for (char *p = s; ok && *p && *p != '\n';) {
    char *end;
    long a = strtol(p, &end, 10), b = a;
    if (end == p) break;
    if (*end == '-') b = strtol(end + 1, &end, 10);
    for (long c = a; c <= b && c < CPU_SETSIZE; c++)
      if (c >= 0) CPU_SET((int)c, set);
    p = *end == ',' ? end + 1 : end;
  }
  return ok && CPU_COUNT(set) ? 0 : -1;
}

// set as a CPU list, for the log
static void cpu_text(const cpu_set_t *set, char *out, size_t n) {
  size_t at = 0;
  out[0] = 0;
  for (int c = 0; c < CPU_SETSIZE && at + 16 < n; c++) {
    if (!CPU_ISSET(c, set)) continue;
    int d = c;
    while (d + 1 < CPU_SETSIZE && CPU_ISSET(d + 1, set)) d++;
    at += (size_t)snprintf(out + at, n - at, d > c ? "%s%d-%d" : "%s%d", at ? "," : "", c, d);
    c = d;
  }
}

// The CPUs that share cpu's L3 (its cache of level 3), or -1
static int l3_of(int cpu, cpu_set_t *set) {
  for (int i = 0; i < 8; i++) {
    char path[128], level[8] = "";
    snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/cache/index%d/level", cpu, i);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int got = fgets(level, sizeof level, f) != NULL;
    fclose(f);
    if (got && atoi(level) == 3) {
      snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/cache/index%d/shared_cpu_list", cpu, i);
      return cpu_list(path, set);
    }
  }
  return -1;
}

// The helper's CPUs and the rest; 0 when the CPU can be split (two cores or more)
static int split(cpu_set_t *mine, cpu_set_t *theirs) {
  cpu_set_t online, group, core, seen;
  if (cpu_list("/sys/devices/system/cpu/online", &online)) return -1;
  CPU_ZERO(mine);
  int last = -1, groups = 0, cores = 0;
  for (int c = 0; c < CPU_SETSIZE; c++)
    if (CPU_ISSET(c, &online)) last = c;
  // the cache groups: the last one, if there are two or more
  CPU_ZERO(&seen);
  for (int c = 0; c < CPU_SETSIZE; c++) {
    if (!CPU_ISSET(c, &online) || CPU_ISSET(c, &seen) || l3_of(c, &group)) continue;
    CPU_OR(&seen, &seen, &group);
    groups++;
  }
  if (groups >= 2 && !l3_of(last, &group)) {
    CPU_AND(mine, &group, &online);
  } else {  // one cache group: the upper half of the cores, whole (a core's hyperthreads together)
    CPU_ZERO(&seen);
    for (int c = 0; c < CPU_SETSIZE; c++) {
      char path[128];
      snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list", c);
      if (!CPU_ISSET(c, &online) || CPU_ISSET(c, &seen) || cpu_list(path, &core)) continue;
      CPU_OR(&seen, &seen, &core);
      cores++;
    }
    CPU_ZERO(&seen);
    for (int c = last, taken = 0; c >= 0 && taken < cores / 2; c--) {
      char path[128];
      snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list", c);
      if (!CPU_ISSET(c, &online) || CPU_ISSET(c, &seen) || cpu_list(path, &core)) continue;
      CPU_OR(&seen, &seen, &core);
      CPU_OR(mine, mine, &core);
      taken++;
    }
    CPU_AND(mine, mine, &online);
  }
  CPU_XOR(theirs, &online, mine);
  CPU_AND(theirs, theirs, &online);
  return CPU_COUNT(mine) && CPU_COUNT(theirs) ? 0 : -1;
}

// The game's thread tid: whether it has a real-time policy (SCHED_FIFO or SCHED_RR), from /proc
static int realtime(pid_t game, pid_t tid) {
  char path[64], s[1024];
  snprintf(path, sizeof path, "/proc/%d/task/%d/stat", (int)game, (int)tid);
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  size_t n = fread(s, 1, sizeof s - 1, f);
  fclose(f);
  s[n] = 0;
  char *p = strrchr(s, ')');  // the name may hold anything: the fields after it
  if (!p) return 0;
  int field = 2;  // ')' ends field 2; the policy is field 41
  for (; *p && field < 41; p++)
    if (*p == ' ') field++;
  int policy = atoi(p);
  return policy == SCHED_FIFO || policy == SCHED_RR;
}

// Every thread of the helper's on its cores, every real-time thread of the game's on the others; how many of the
// game's are kept there. Under g_apart_lock.
static int keep_apart(void) {
  DIR *d = opendir("/proc/self/task");
  for (struct dirent *e; d && (e = readdir(d));)
    if (e->d_name[0] != '.') sched_setaffinity((pid_t)atoi(e->d_name), sizeof g_mine, &g_mine);
  if (d) closedir(d);
  char path[64];
  snprintf(path, sizeof path, "/proc/%d/task", (int)g_game);
  d = g_game ? opendir(path) : NULL;
  for (struct dirent *e; d && (e = readdir(d));) {
    pid_t tid = (pid_t)atoi(e->d_name);
    if (tid <= 0 || !realtime(g_game, tid)) continue;
    int i = 0;
    while (i < g_nmoved && g_moved[i].tid != tid) i++;
    if (i == g_nmoved) {
      if (g_nmoved == MAX_APART || sched_getaffinity(tid, sizeof g_moved[i].before, &g_moved[i].before)) continue;
      g_moved[i].tid = tid;
      g_nmoved++;
    }
    sched_setaffinity(tid, sizeof g_theirs, &g_theirs);
  }
  if (d) closedir(d);
  g_apart_at = mono();
  return g_nmoved;
}

const char *platform_separating(int on) {
  static char line[512];
  const char *e = getenv("RS_STEMS_APART");
  if (!g_game || (on && g_gpu)) return NULL;
  if (e && *e == '0') return on ? "apart from the game: off (RS_STEMS_APART=0)" : NULL;
  pthread_mutex_lock(&g_apart_lock);
  const char *said = NULL;
  if (on && !g_apart && !split(&g_mine, &g_theirs) && !sched_getaffinity(0, sizeof g_own_before, &g_own_before)) {
    g_apart = 1;
    g_nmoved = 0;
    int n = keep_apart();
    char mine[200], theirs[200];
    cpu_text(&g_mine, mine, sizeof mine);
    cpu_text(&g_theirs, theirs, sizeof theirs);
    snprintf(line, sizeof line, "apart from the game: the helper on CPUs %s, the game's real-time threads (%d) on %s",
             mine, n, theirs);
    said = line;
  } else if (!on && g_apart) {
    for (int i = 0; i < g_nmoved; i++) sched_setaffinity(g_moved[i].tid, sizeof g_moved[i].before, &g_moved[i].before);
    DIR *d = opendir("/proc/self/task");
    for (struct dirent *de; d && (de = readdir(d));)
      if (de->d_name[0] != '.') sched_setaffinity((pid_t)atoi(de->d_name), sizeof g_own_before, &g_own_before);
    if (d) closedir(d);
    snprintf(line, sizeof line, "the game's real-time threads (%d) have their CPUs back", g_nmoved);
    said = line;
    g_apart = 0;
  }
  pthread_mutex_unlock(&g_apart_lock);
  return said;
}

// Every 2 s of a separation, the threads looked at again (the model's calls)
static void apart_again(void) {
  pthread_mutex_lock(&g_apart_lock);
  if (g_apart && mono() - g_apart_at >= 2.0) keep_apart();
  pthread_mutex_unlock(&g_apart_lock);
}

// ------------------------------------------------------------------------------------------------
// The model in ONNX Runtime
// ------------------------------------------------------------------------------------------------
static const OrtApi *g_ort;
static OrtEnv *g_env;
static OrtSession *g_session;
static OrtMemoryInfo *g_mem;
static pthread_mutex_t g_model_lock = PTHREAD_MUTEX_INITIALIZER;

struct model_out {
  OrtValue *v[2];  // x_out, xt_out
};

static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + t.tv_nsec * 1e-9;
}

// An OrtStatus as err: -1 (and the status released), or 0 without one. Its message without the place in ONNX
// Runtime's source it may start with ("/onnxruntime_src/...cc:2059 ... [ONNXRuntimeError] : 1 : FAIL : ").
static int bad(OrtStatus *st, const char *what, char *err, size_t errlen) {
  if (!st) return 0;
  const char *m = g_ort->GetErrorMessage(st), *p = strstr(m, "[ONNXRuntimeError] : "), *q;
  if (p) {
    m = p + strlen("[ONNXRuntimeError] : ");
    for (int i = 0; i < 2 && (q = strstr(m, " : ")); i++) m = q + 3;
  }
  snprintf(err, errlen, "%s: %s", what, m);
  for (size_t n = strlen(err); n && (err[n - 1] == '\n' || err[n - 1] == ' ');) err[--n] = 0;
  g_ort->ReleaseStatus(st);
  return -1;
}

// RS_STEMS_THREADS, else a third of the CPUs, 1 to 4: the network gains little from more (it waits on memory as
// much as on the CPU), and the rest are the game's
static int threads(void) {
  const char *e = getenv("RS_STEMS_THREADS");
  int n = e && *e ? atoi(e) : (int)sysconf(_SC_NPROCESSORS_ONLN) / 3;
  return n < 1 ? 1 : n > 16 ? 16 : !(e && *e) && n > 4 ? 4 : n;
}

// The network on an NVIDIA GPU, through CUDA: where ONNX Runtime's GPU package is in gpu/ beside the helper (its
// libonnxruntime.so.1, libonnxruntime_providers_shared.so and libonnxruntime_providers_cuda.so, the same version as the
// helper's own, for CUDA 12 or 13), with the CUDA and cuDNN 9 it asks for: NVIDIA's libraries in gpu/nvidia/, else the
// system's. They're too large to carry. On another GPU (AMD's, Intel's), through Vulkan: where ONNX Runtime's WebGPU
// plugin is in gpu/ instead (webgpu_open). Else, or with RS_STEMS_GPU=0, or when the GPU won't take the model, the CPU.
// The Mac keeps the model off the GPU, which the game draws with; a GPU of its own (a desktop's card) has room enough
// beside Rocksmith, and the CPU of a machine that has one is the game's.
static char g_device[700] = "the CPU";
static char g_model_path[4096];

const char *model_device(void) { return g_device; }

// NVIDIA's libraries in dir (the CUDA runtime, cuBLAS, cuRAND, cuDNN and NVRTC, as NVIDIA's own packages of them on
// PyPI have them): opened before ONNX Runtime's CUDA provider, which then finds them by name, as cuDNN finds its own
// pieces, and not the system's (only those: not NVBLAS, which would stand in for the system's BLAS, nor NVRTC's .alt
// builds). Each in turn, and again while one that needs another not yet open does: no order to keep. How many are open.
static int nvidia_open(const char *dir) {
  char *names[64];
  int n = 0, open = 0;
  DIR *d = opendir(dir);
  for (struct dirent *de; d && (de = readdir(d)) && n < 64;)
    if ((!strncmp(de->d_name, "libcu", 5) || !strncmp(de->d_name, "libnvrtc", 8)) && strstr(de->d_name, ".so") &&
        !strstr(de->d_name, ".alt.") && (names[n] = strdup(de->d_name)))
      n++;
  if (d) closedir(d);
  for (int more = 1; more;) {
    more = 0;
    for (int i = 0; i < n; i++) {
      if (!names[i]) continue;
      char path[4400];
      snprintf(path, sizeof path, "%s/%s", dir, names[i]);
      if (dlopen(path, RTLD_NOW | RTLD_GLOBAL)) {
        free(names[i]);
        names[i] = NULL;
        more = 1;
        open++;
      }
    }
  }
  for (int i = 0; i < n; i++) free(names[i]);
  return open;
}

// ONNX Runtime from dir: opened here, not linked, so that a GPU package that won't do leaves the helper's own to run
static const OrtApi *ort_open(const char *dir, char *why, size_t whylen) {
  char lib[4200];
  snprintf(lib, sizeof lib, "%s/libonnxruntime.so.1", dir);
  void *h = dlopen(lib, RTLD_NOW | RTLD_LOCAL);
  if (!h) {
    snprintf(why, whylen, "%s", dlerror());
    return NULL;
  }
  const OrtApiBase *(*base_of)(void) = (const OrtApiBase *(*)(void))dlsym(h, "OrtGetApiBase");
  const OrtApiBase *base = base_of ? base_of() : NULL;
  const OrtApi *api = base ? base->GetApi(ORT_API_VERSION) : NULL;
  if (!api) {
    snprintf(why, whylen, "%s: ONNX Runtime %s, not the version this was built for", lib,
             base ? base->GetVersionString() : "?");
    dlclose(h);
  }
  return api;
}

// --- On another GPU, through Vulkan ---
// ONNX Runtime's WebGPU plugin (libonnxruntime_providers_webgpu.so, from its package on PyPI: gpu.sh) in gpu/, with
// the helper's own ONNX Runtime: Dawn, in the plugin, runs the network on a GPU through the system's Vulkan
// (libvulkan.so.1 and the GPU's driver for it). Not on a GPU built into the processor that the game draws with: the
// network's work reaches the GPU in pieces that each take tens of milliseconds there, and the game's frames wait behind
// them (on a Ryzen 5 4650GE's graphics, the main menu's 60 frames a second went to 5 while a song separated, and to 17
// with the work handed over a piece at a time; with the song on its CPU, 59). A card does each piece many times faster
// (with the game on an RTX 2080 Ti, songs separated there through CUDA with no slowdown seen in play), so a card is
// taken even where the game draws with it, though one the game doesn't draw with first; a GPU built into the processor
// only where the game draws with another; else the CPU. RS_STEMS_GPU=shared takes the game's all the same.
// Where Vulkan has no GPU but a software one (llvmpipe), Dawn would take that, which separates 13 times slower than the
// CPU: only a GPU is taken. Dawn takes the GPU by its place in its own list (the plugin's adapterIndex: dawn_index),
// and after the first segment the kernel's count of the helper's work on each GPU says it went to the one meant.
#define WEBGPU_LIB "libonnxruntime_providers_webgpu.so"
#define WEBGPU_EP "WebGpuExecutionProvider"
#define VK_MOST 16   // GPUs looked at
#define GAME_MOST 8  // GPUs of the game's
static const OrtEpDevice *g_webgpu;  // the plugin's device, once it is registered
static char g_adapter[12];           // the GPU's place in Dawn's list, for the plugin
static char g_vk_pci[16];            // and its PCI address, where its driver gives it

// Vulkan's own, only as much of it as is asked here (its header isn't needed to build)
typedef struct {
  int type;
  const void *next;
  const char *app;
  uint32_t app_version;
  const char *engine;
  uint32_t engine_version, api;
} vk_app_info;
typedef struct {
  int type;
  const void *next;
  uint32_t flags;
  const vk_app_info *app;
  uint32_t layers;
  const char *const *layer_names;
  uint32_t extensions;
  const char *const *extension_names;
} vk_instance_info;
typedef struct {
  uint32_t api, driver, vendor, device;
  int kind;  // other, integrated, discrete, virtual, CPU
  char name[256];
  uint64_t rest[128];  // the rest (824 bytes in all, in Vulkan 1.4)
} vk_properties;
typedef struct {
  int type;  // (VkPhysicalDeviceProperties2)
  void *next;
  vk_properties p;
} vk_properties2;
typedef struct {
  int type;  // (VkPhysicalDevicePCIBusInfoPropertiesEXT)
  void *next;
  uint32_t domain, bus, device, function;
} vk_pci_bus;
typedef struct {
  char name[256];
  uint32_t version;
} vk_extension;
typedef void (*vk_fn)(void);

typedef struct {
  int kind;  // as Vulkan has it: 0 another, 1 built into the processor, 2 a card, 3 a virtual machine's, 4 software
  char name[256];
  char pci[16];  // its PCI address as sysfs writes it (0000:03:00.0), where its driver gives it; else ""
} vk_gpu;

// The device has that extension
static int vk_has(int (*list)(void *, const char *, uint32_t *, vk_extension *), void *device, const char *name) {
  uint32_t n = 0;
  if (list(device, NULL, &n, NULL) < 0 || !n) return 0;
  vk_extension *e = calloc(n, sizeof *e);
  int has = 0;
  if (e && list(device, NULL, &n, e) >= 0)
    for (uint32_t i = 0; i < n && !has; i++) has = !strncmp(e[i].name, name, sizeof e[i].name);
  free(e);
  return has;
}

// The GPUs Vulkan has, in its order: how many (VK_MOST at most), or -1 with why. Dawn's instance, made later in this
// process, has to see them in the same order: Mesa's device-select layer, which would put one first by what the
// instance's surface extensions find of the desktop (or by DRI_PRIME), is turned off for both.
static int vulkan_gpus(vk_gpu *gpus, char *why, size_t whylen) {
  setenv("NODEVICE_SELECT", "1", 1);
  void *h = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);  // left open: Dawn opens it again
  if (!h) {
    snprintf(why, whylen, "no Vulkan on the system (libvulkan.so.1)");
    return -1;
  }
  vk_fn (*proc)(void *, const char *) = (vk_fn(*)(void *, const char *))dlsym(h, "vkGetInstanceProcAddr");
  int (*create_instance)(const vk_instance_info *, const void *, void **) =
      proc ? (int (*)(const vk_instance_info *, const void *, void **))proc(NULL, "vkCreateInstance") : NULL;
  vk_app_info app = {0, NULL, "rs-stems", 1, NULL, 0, (1u << 22) | (1u << 12)};  // (VkApplicationInfo, Vulkan 1.1)
  vk_instance_info info = {1, NULL, 0, &app, 0, NULL, 0, NULL};                  // (VkInstanceCreateInfo)
  void *instance = NULL;
  if (!create_instance || create_instance(&info, NULL, &instance) || !instance) {
    snprintf(why, whylen, "Vulkan doesn't start");
    return -1;
  }
  void (*destroy)(void *, const void *) = (void (*)(void *, const void *))proc(instance, "vkDestroyInstance");
  int (*enumerate)(void *, uint32_t *, void **) =
      (int (*)(void *, uint32_t *, void **))proc(instance, "vkEnumeratePhysicalDevices");
  void (*properties)(void *, vk_properties *) =
      (void (*)(void *, vk_properties *))proc(instance, "vkGetPhysicalDeviceProperties");
  void (*properties2)(void *, vk_properties2 *) =
      (void (*)(void *, vk_properties2 *))proc(instance, "vkGetPhysicalDeviceProperties2");
  int (*extensions)(void *, const char *, uint32_t *, vk_extension *) =
      (int (*)(void *, const char *, uint32_t *, vk_extension *))proc(instance, "vkEnumerateDeviceExtensionProperties");
  void *devices[VK_MOST];
  uint32_t n = VK_MOST;
  if (!enumerate || !properties || enumerate(instance, &n, devices) < 0) n = 0;
  for (uint32_t i = 0; i < n; i++) {
    vk_properties p;
    memset(&p, 0, sizeof p);
    properties(devices[i], &p);
    gpus[i].kind = p.kind >= 0 && p.kind <= 4 ? p.kind : 0;
    snprintf(gpus[i].name, sizeof gpus[i].name, "%.*s", (int)sizeof p.name, p.name);
    gpus[i].pci[0] = 0;
    if (properties2 && extensions && vk_has(extensions, devices[i], "VK_EXT_pci_bus_info")) {
      vk_pci_bus bus = {1000212000, NULL, 0, 0, 0, 0};
      vk_properties2 p2 = {1000059001, &bus, {0}};
      properties2(devices[i], &p2);
      snprintf(gpus[i].pci, sizeof gpus[i].pci, "%04x:%02x:%02x.%x", bus.domain & 0xffff, bus.bus & 0xff,
               bus.device & 0x1f, bus.function & 7);
    }
  }
  if (destroy) destroy(instance, NULL);
  return (int)n;
}

// How much work a GPU's device file has done, as the kernel counts it in its fdinfo (its engines' time, or Intel xe's
// cycles): the sum, 0 for none, -1 where the kernel doesn't count it
static long long gpu_work(const char *fdinfo) {
  FILE *f = fopen(fdinfo, "r");
  if (!f) return -1;
  char line[256];
  long long sum = 0;
  int counted = 0, amdgpu = 0;
  while (fgets(line, sizeof line, f))
    if ((!strncmp(line, "drm-engine-", 11) && strncmp(line, "drm-engine-capacity-", 20)) ||
        !strncmp(line, "drm-cycles-", 11)) {
      const char *v = strchr(line, ':');
      if (v) sum += strtoll(v + 1, NULL, 10), counted = 1;
    } else if (!strncmp(line, "drm-driver:", 11) && strstr(line + 11, "amdgpu"))
      amdgpu = 1;  // which lists only the engines that have done work: none listed, none done
  fclose(f);
  return counted ? sum : amdgpu ? 0 : -1;
}

// The PCI address of a GPU's device file (by its device number): a DRM node's, from sysfs; one of NVIDIA's
// (/dev/nvidiaN), by its number in the driver's list of GPUs. 1, or 0 where it isn't a GPU's of either kind.
static int gpu_pci(dev_t rdev, char *pci, size_t len) {
  char path[300], real[PATH_MAX];
  if (major(rdev) == 226) {
    snprintf(path, sizeof path, "/sys/dev/char/%u:%u/device", major(rdev), minor(rdev));
    if (!realpath(path, real)) return 0;
    char *t = strrchr(real, '/');
    if (t && !strncmp(t, "/virtio", 7)) *t = 0;  // (a virtual machine's GPU: the PCI device is the one above)
    const char *b = strrchr(real, '/');
    b = b ? b + 1 : real;
    if (!strchr(b, ':') || !strchr(b, '.') || strlen(b) >= len) return 0;  // (a PCI device's name)
    snprintf(pci, len, "%s", b);
    return 1;
  }
  if (major(rdev) != 195 || minor(rdev) >= 254) return 0;  // (254 and 255: nvidia-modeset, nvidiactl)
  int found = 0;
  DIR *d = opendir("/proc/driver/nvidia/gpus");
  for (struct dirent *de; d && !found && (de = readdir(d));) {
    if (de->d_name[0] == '.' || strlen(de->d_name) >= len) continue;
    snprintf(path, sizeof path, "/proc/driver/nvidia/gpus/%s/information", de->d_name);
    FILE *f = fopen(path, "r");
    char line[256];
    while (f && !found && fgets(line, sizeof line, f))
      if (!strncmp(line, "Device Minor:", 13) && (unsigned)atoi(line + 13) == minor(rdev)) {
        snprintf(pci, len, "%s", de->d_name);
        found = 1;
      }
    if (f) fclose(f);
  }
  if (d) closedir(d);
  return found;
}

// The GPUs a process draws with: each GPU whose device file it holds and has done work through (or, where the kernel
// doesn't count that, holds at all), by PCI address. How many (GAME_MOST at most), or -1 where its files can't be read.
static int gpus_of(pid_t pid, char pci[][16]) {
  char dir[64];
  snprintf(dir, sizeof dir, "/proc/%d/fd", (int)pid);
  DIR *d = opendir(dir);
  if (!d) return -1;
  int n = 0;
  for (struct dirent *de; (de = readdir(d)) && n < GAME_MOST;) {
    char path[128], info[128], p[16];
    struct stat st;
    if (de->d_name[0] == '.') continue;
    snprintf(path, sizeof path, "%s/%s", dir, de->d_name);
    if (stat(path, &st) || !S_ISCHR(st.st_mode) || (major(st.st_rdev) != 226 && major(st.st_rdev) != 195)) continue;
    snprintf(info, sizeof info, "/proc/%d/fdinfo/%s", (int)pid, de->d_name);
    if (major(st.st_rdev) == 226 && !gpu_work(info)) continue;  // opened, not drawn with (a library looking)
    if (!gpu_pci(st.st_rdev, p, sizeof p)) continue;
    int seen = 0;
    for (int i = 0; i < n && !seen; i++) seen = !strcmp(pci[i], p);
    if (!seen) snprintf(pci[n++], 16, "%s", p);
  }
  closedir(d);
  return n;
}

// The GPU the helper's own work went to, as the kernel counts it: the PCI address of its device file that has done the
// most. 0 where none is counted (NVIDIA's driver, which counts nothing there).
static int own_gpu(char *pci, size_t len) {
  DIR *d = opendir("/proc/self/fd");
  long long most = 0;
  int found = 0;
  for (struct dirent *de; d && (de = readdir(d));) {
    char path[128], info[128], p[16];
    struct stat st;
    if (de->d_name[0] == '.') continue;
    snprintf(path, sizeof path, "/proc/self/fd/%s", de->d_name);
    if (stat(path, &st) || !S_ISCHR(st.st_mode) || major(st.st_rdev) != 226) continue;
    snprintf(info, sizeof info, "/proc/self/fdinfo/%s", de->d_name);
    long long w = gpu_work(info);
    if (w > most && gpu_pci(st.st_rdev, p, sizeof p)) {
      most = w;
      snprintf(pci, len, "%s", p);
      found = 1;
    }
  }
  if (d) closedir(d);
  return found;
}

// Its place in Dawn's list of adapters, which the plugin's adapterIndex counts in: Vulkan's order, sorted (keeping
// that order where they're alike) by kind, cards and virtual machines' first, then built-in GPUs, then software, then
// the rest (Dawn's SortAdapters, for high performance)
static int dawn_index(const vk_gpu *gpus, int n, int which) {
  static const int order[5] = {3, 1, 0, 0, 2};  // by Vulkan's kind
  int r = order[gpus[which].kind], k = 0;
  for (int i = 0; i < n; i++)
    if (order[gpus[i].kind] < r || (order[gpus[i].kind] == r && i < which)) k++;
  return k;
}

// The GPU to separate on, through Vulkan: 1 with its name, its place in Dawn's list and its PCI address set
// (g_adapter, g_vk_pci); or 0 with why not. A card the game doesn't draw with, then the card it does, then a GPU built
// into the processor or a virtual machine's that it doesn't; never software, nor a GPU built in or a virtual machine's
// that the game draws with. The game's: while serving, the game's (the helper's parent); else RS_STEMS_GAME_PID's,
// where it's set (for a test), or those RS_STEMS_GAME_PCI names (gpu.sh's). RS_STEMS_GPU=shared lets any be the game's.
static int vulkan_gpu(char *name, size_t namelen, char *why, size_t whylen) {
  vk_gpu gpus[VK_MOST];
  int n = vulkan_gpus(gpus, why, whylen);
  if (n < 0) return 0;
  if (!g_game) {  // (not serving: gpu.sh's check, which compares the GPUs Vulkan has with the kernel's, by PCI address,
                  // "?" for one whose driver doesn't give it; not software, such as lavapipe, which has none and is
                  // no GPU of the kernel's)
    char list[VK_MOST * 14 + 1] = "";
    for (int i = 0; i < n; i++) {
      if (gpus[i].kind == 4) continue;
      size_t m = strlen(list);
      snprintf(list + m, sizeof list - m, " %s", *gpus[i].pci ? gpus[i].pci : "?");
    }
    fprintf(stderr, "rs-stems: Vulkan's GPUs:%s\n", list);
  }
  const char *e = getenv("RS_STEMS_GPU"), *test = getenv("RS_STEMS_GAME_PID"), *at = getenv("RS_STEMS_GAME_PCI");
  int shared = e && !strcmp(e, "shared");
  pid_t game = g_game ? g_game : test && *test ? (pid_t)atoi(test) : 0;
  char games[GAME_MOST][16];
  int n_game = game && !shared ? gpus_of(game, games) : 0;
  // RS_STEMS_GAME_PCI, without a game: the GPUs it would draw with, by PCI address (gpu.sh's check of the GPU the
  // helper takes then: 0000:03:00.0, several with commas)
  if (!game && !shared && at)
    for (const char *p = at; *p && n_game < GAME_MOST; p += strcspn(p, ","), p += *p == ',') {
      size_t len = strcspn(p, ",");
      if (len && len < sizeof games[0]) snprintf(games[n_game++], sizeof games[0], "%.*s", (int)len, p);
    }
  if (n_game < 0) {
    snprintf(why, whylen, "the GPU the game draws with can't be told (its files in /proc can't be read)");
    return 0;
  }
  // by Vulkan's kind (another, built in, a card, a virtual machine's, software): one the game doesn't draw with, and
  // one it does
  static const int apart[5] = {0, 3, 5, 2, 0}, beside[5] = {0, 0, 4, 0, 0};
  int best = -1, score = 0, shares = 0, theirs = -1;
  char others[300] = "";
  for (int i = 0; i < n; i++) {
    if (!apart[gpus[i].kind]) {
      size_t m = strlen(others);
      snprintf(others + m, sizeof others - m, "%s%s", m ? ", " : "", gpus[i].name);
      continue;
    }
    int its = 0;  // the game's: one it draws with, or, where it draws with any, one whose address isn't known
    for (int j = 0; j < n_game && !its; j++) its = !*gpus[i].pci || !strcmp(gpus[i].pci, games[j]);
    if (its && theirs < 0) theirs = i;
    int sc = its ? beside[gpus[i].kind] : apart[gpus[i].kind];
    if (sc > score) best = i, score = sc, shares = its;
  }
  if (best < 0) {
    if (theirs >= 0)
      snprintf(why, whylen,
               "%.250s, which the game draws with, is %s, and separating there holds up the game's frames "
               "(RS_STEMS_GPU=shared uses it all the same)", gpus[theirs].name,
               gpus[theirs].kind == 3 ? "a virtual machine's" : "built into the processor");
    else
      snprintf(why, whylen, "Vulkan has no GPU%s%.250s", *others ? ", only " : "", others);
    return 0;
  }
  snprintf(name, namelen, "%s%s%s%s", gpus[best].name, *gpus[best].pci ? ", at " : "", gpus[best].pci,
           shares ? ", which the game draws with too" : "");
  snprintf(g_adapter, sizeof g_adapter, "%d", dawn_index(gpus, n, best));
  snprintf(g_vk_pci, sizeof g_vk_pci, "%s", gpus[best].pci);
  return 1;
}

// The kernel counts the work done on the GPU at that PCI address (amdgpu's, i915's and xe's, from Linux 5.19 on):
// a device file of its own, opened here, has the count
static int counted(const char *pci) {
  char path[300];
  snprintf(path, sizeof path, "/sys/bus/pci/devices/%s/drm", pci);
  DIR *d = opendir(path);
  int is = 0;
  for (struct dirent *de; d && !is && (de = readdir(d));) {
    if (strncmp(de->d_name, "renderD", 7)) continue;
    snprintf(path, sizeof path, "/dev/dri/%s", de->d_name);
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) break;
    snprintf(path, sizeof path, "/proc/self/fdinfo/%d", fd);
    is = gpu_work(path) >= 0;
    close(fd);
  }
  if (d) closedir(d);
  return is;
}

// After the first segment on the GPU: 0 where the work went to the GPU meant, or where the kernel doesn't count it
// there; -1 with why where it went to another, or where the GPU meant is counted and none went to it (Dawn's list is
// shorter than Vulkan's where Dawn passes over a GPU, and its place then names the next: a software one, or a GPU not
// counted)
static int on_the_gpu_meant(char *why, size_t whylen) {
  char used[16];
  if (!*g_vk_pci) return 0;
  if (own_gpu(used, sizeof used)) {
    if (!strcmp(used, g_vk_pci)) return 0;
    snprintf(why, whylen, "the WebGPU plugin took the GPU at %s, not the one at %s", used, g_vk_pci);
    return -1;
  }
  if (!counted(g_vk_pci)) return 0;
  snprintf(why, whylen, "the WebGPU plugin's work didn't go to the GPU at %s", g_vk_pci);
  return -1;
}

// The WebGPU plugin at lib, registered with ONNX Runtime, and its device: 0, or -1 with why
static int webgpu_open(const char *lib, char *why, size_t whylen) {
  if (bad(g_ort->RegisterExecutionProviderLibrary(g_env, "webgpu", lib), "the WebGPU plugin", why, whylen)) return -1;
  const OrtEpDevice *const *devices = NULL;
  size_t n = 0;
  if (bad(g_ort->GetEpDevices(g_env, &devices, &n), "the WebGPU plugin", why, whylen)) return -1;
  for (size_t i = 0; i < n; i++)
    if (!strcmp(g_ort->EpDevice_EpName(devices[i]), WEBGPU_EP)) {
      g_webgpu = devices[i];
      return 0;
    }
  snprintf(why, whylen, "the WebGPU plugin found no GPU");
  return -1;
}

// The session, on the GPU (gpu: 1 through CUDA, 2 through Vulkan) or the CPU. 0, or -1 with err.
static int create(const char *path, int gpu, char *err, size_t errlen) {
  OrtSessionOptions *so = NULL;
  if (bad(g_ort->CreateSessionOptions(&so), "ONNX Runtime", err, errlen)) return -1;
  // Memory: no pool of its own for each run's memory, which would keep its peak between songs, and no plan of a whole
  // run's memory made in advance ("memory pattern": one block for all of it), which with the song's own buffers took
  // the helper to 4.2 GB for a song of 6 minutes; without the two, 3.0 GB, and a little faster. Threads that sleep
  // when there's nothing to do, not spin.
  int rc = bad(g_ort->SetIntraOpNumThreads(so, threads()), "threads", err, errlen) ||
           bad(g_ort->SetInterOpNumThreads(so, 1), "threads", err, errlen) ||
           bad(g_ort->SetSessionGraphOptimizationLevel(so, ORT_ENABLE_ALL), "options", err, errlen) ||
           bad(g_ort->DisableCpuMemArena(so), "options", err, errlen) ||
           bad(g_ort->DisableMemPattern(so), "options", err, errlen) ||
           bad(g_ort->AddSessionConfigEntry(so, "session.intra_op.allow_spinning", "0"), "options", err, errlen);
  if (!rc && gpu == 1) {
    // the GPU's memory as it is asked for, not in doublings; the convolutions' algorithms by cuDNN's heuristics, not
    // timed one by one on the first segment (which also asks for large workspaces)
    static const char *const keys[] = {"arena_extend_strategy", "cudnn_conv_algo_search"};
    static const char *const values[] = {"kSameAsRequested", "HEURISTIC"};
    OrtCUDAProviderOptionsV2 *cuda = NULL;
    rc = bad(g_ort->CreateCUDAProviderOptions(&cuda), "CUDA", err, errlen) ||
         bad(g_ort->UpdateCUDAProviderOptions(cuda, keys, values, 2), "CUDA", err, errlen) ||
         bad(g_ort->SessionOptionsAppendExecutionProvider_CUDA_V2(so, cuda), "CUDA", err, errlen);
    if (cuda) g_ort->ReleaseCUDAProviderOptions(cuda);
  } else if (!rc && gpu == 2) {
    // the GPU vulkan_gpu chose, by its place in Dawn's list as sorted for high performance (the plugin's other
    // settings: as they are, which were the fastest)
    const char *keys[] = {"powerPreference", "adapterIndex"}, *values[] = {"high-performance", g_adapter};
    rc = bad(g_ort->SessionOptionsAppendExecutionProvider_V2(so, g_env, &g_webgpu, 1, keys, values, 2), "WebGPU", err,
             errlen);
  }
  rc = rc || bad(g_ort->CreateSession(g_env, path, so, &g_session), "the model doesn't load", err, errlen);
  g_ort->ReleaseSessionOptions(so);
  if (rc && g_session) {
    g_ort->ReleaseSession(g_session);
    g_session = NULL;
  }
  return rc ? -1 : 0;
}

// A segment of silence through a new session on the GPU: what the GPU can't do (cuDNN not there or too old, a card that
// CUDA's code isn't built for, too little of its memory free) shows here, and not in the middle of a song
static int first_run(char *err, size_t errlen) {
  float *x = calloc(4 * (size_t)SPEC_PLANE, sizeof(float)), *xt = calloc(2 * (size_t)FOLD, sizeof(float));
  model_out *o = NULL;
  int rc = -1;
  if (!x || !xt)
    snprintf(err, errlen, "out of memory");
  else
    rc = model_predict(x, xt, &o, err, errlen);
  model_release(o);
  free(x);
  free(xt);
  return rc;
}

static int load_locked(const char *home, double *secs, char *err, size_t errlen) {
  if (g_session) return 0;
  double t = now();
  char why[512] = "";
  snprintf(g_model_path, sizeof g_model_path, "%s/%s", home, MODEL_NAME);
  if (access(g_model_path, R_OK)) FAIL("no model at %s (stems/install.sh)", g_model_path);
  int gpu = 0, nvidia = 0;  // gpu: 1 through CUDA, 2 through Vulkan
  char plugin[4300] = "", vulkan[320] = "";
  if (!g_ort) {
    const char *e = getenv("RS_STEMS_GPU");
    char dir[4200], cuda[4300], nv[4300];
    snprintf(dir, sizeof dir, "%s/gpu", home);
    snprintf(cuda, sizeof cuda, "%s/libonnxruntime_providers_cuda.so", dir);
    snprintf(nv, sizeof nv, "%s/nvidia", dir);
    // (a whole path: ONNX Runtime takes a relative one from its own folder)
    snprintf(plugin, sizeof plugin, "%s/" WEBGPU_LIB, dir);
    if (e && *e == '0')
      snprintf(g_device, sizeof g_device, "the CPU (RS_STEMS_GPU=0)");
    else if (!access(cuda, R_OK)) {
      if ((nvidia = nvidia_open(nv)), (g_ort = ort_open(dir, why, sizeof why)))
        gpu = 1;
      else
        snprintf(g_device, sizeof g_device, "the CPU (not the GPU: %.600s)", why);
    } else if (!access(plugin, R_OK)) {
      if (vulkan_gpu(vulkan, sizeof vulkan, why, sizeof why))
        gpu = 2;
      else
        snprintf(g_device, sizeof g_device, "the CPU (not the GPU: %.600s)", why);
    } else
      snprintf(g_device, sizeof g_device, "the CPU (nothing for the GPU in %s)", dir);
    if (!g_ort && !(g_ort = ort_open(home, err, errlen))) return -1;
  }
  if (!g_env) {
    if (bad(g_ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "rs-stems", &g_env), "ONNX Runtime", err, errlen)) return -1;
    OrtStatus *st = g_ort->DisableTelemetryEvents(g_env);  // (ORT_DISABLE_TELEMETRY has done it: platform_init)
    if (st) g_ort->ReleaseStatus(st);
  }
  if (!g_mem && bad(g_ort->CreateCpuMemoryInfo(OrtDeviceAllocator, OrtMemTypeDefault, &g_mem), "ONNX Runtime", err,
                    errlen))
    return -1;
  if (gpu == 2 && webgpu_open(plugin, why, sizeof why)) {
    gpu = 0;
    snprintf(g_device, sizeof g_device, "the CPU (not the GPU: %.600s)", why);
  }
  // the GPU tried once: after it has failed, the CPU (to_cpu)
  if (gpu && !create(g_model_path, gpu, why, sizeof why) && !first_run(why, sizeof why) &&
      !(gpu == 2 && on_the_gpu_meant(why, sizeof why))) {
    g_gpu = 1;
    if (gpu == 2)
      snprintf(g_device, sizeof g_device, "the GPU, through Vulkan (%s)", vulkan);
    else
      snprintf(g_device, sizeof g_device, "the GPU, through CUDA (%s)",
               nvidia ? "NVIDIA's libraries in gpu/nvidia" : "the system's CUDA and cuDNN");
  } else if (gpu) {
    if (g_session) g_ort->ReleaseSession(g_session);
    g_session = NULL;
    snprintf(g_device, sizeof g_device, "the CPU (not the GPU: %.600s)", why);
  }
  if (!g_session && create(g_model_path, 0, err, errlen)) return -1;
  *secs = now() - t;
  return 0;
}

// The GPU failed in the middle of a song (its memory taken by something else, the driver gone): the session again on
// the CPU, for the rest of it and the songs after. 0 when it's there.
static int to_cpu(const char *why) {
  char err[512];
  pthread_mutex_lock(&g_model_lock);
  g_gpu = 0;
  snprintf(g_device, sizeof g_device, "the CPU (the GPU failed: %.600s)", why);
  g_ort->ReleaseSession(g_session);
  g_session = NULL;
  int rc = create(g_model_path, 0, err, sizeof err);
  pthread_mutex_unlock(&g_model_lock);
  return rc;
}

int model_load(const char *home, double *secs, char *err, size_t errlen) {
  pthread_mutex_lock(&g_model_lock);
  int rc = load_locked(home, secs, err, errlen);
  pthread_mutex_unlock(&g_model_lock);
  return rc;
}

// The output's shape, which must be (1, planes, rows, cols)
static int shaped(OrtValue *v, int64_t planes, int64_t rows, int64_t cols) {
  OrtTensorTypeAndShapeInfo *info = NULL;
  int64_t d[4] = {0};
  size_t n = 0;
  int ok = !g_ort->GetTensorTypeAndShape(v, &info) && !g_ort->GetDimensionsCount(info, &n) && n == 4 &&
           !g_ort->GetDimensions(info, d, 4);
  ONNXTensorElementDataType type = ONNX_TENSOR_ELEMENT_DATA_TYPE_UNDEFINED;
  if (ok) ok = !g_ort->GetTensorElementType(info, &type);
  if (info) g_ort->ReleaseTensorTypeAndShapeInfo(info);
  return ok && type == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT && d[0] == 1 && d[1] == planes && d[2] == rows &&
         d[3] == cols;
}

int model_predict(float *x, float *xt, model_out **out_, char *err, size_t errlen) {
  static const int64_t xs[4] = {1, 4, FRAMES, BINS}, ts[4] = {1, 2, FOLD_ROWS, FOLD_W};
  static const char *const in_names[2] = {"x", "xt"}, *const out_names[2] = {"x_out", "xt_out"};
  OrtValue *in[2] = {NULL, NULL};
  apart_again();
  model_out *o = calloc(1, sizeof *o);
  if (!o) FAIL("out of memory");
  int rc = bad(g_ort->CreateTensorWithDataAsOrtValue(g_mem, x, 4 * (size_t)SPEC_PLANE * sizeof(float), xs, 4,
                                                     ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in[0]),
               "the model's inputs", err, errlen) ||
           bad(g_ort->CreateTensorWithDataAsOrtValue(g_mem, xt, 2 * (size_t)FOLD * sizeof(float), ts, 4,
                                                     ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in[1]),
               "the model's inputs", err, errlen);
  for (int tries = 0; !rc; tries++) {
    if (!bad(g_ort->Run(g_session, NULL, in_names, (const OrtValue *const *)in, 2, out_names, 2, o->v), "the model",
             err, errlen))
      break;
    for (int i = 0; i < 2; i++) {
      if (o->v[i]) g_ort->ReleaseValue(o->v[i]);
      o->v[i] = NULL;
    }
    if (tries || !g_gpu || to_cpu(err)) rc = -1;
  }
  for (int i = 0; i < 2; i++)
    if (in[i]) g_ort->ReleaseValue(in[i]);
  if (!rc && (!shaped(o->v[0], 24, FRAMES, BINS) || !shaped(o->v[1], 12, FOLD_ROWS, FOLD_W))) {
    snprintf(err, errlen, "the model's outputs aren't the float32 x_out and xt_out this expects");
    rc = -1;
  }
  if (rc) {
    model_release(o);
    return -1;
  }
  *out_ = o;
  return 0;
}

void model_read(model_out *o, int src, float *const gather[2], model_reader fn, void *ctx) {
  (void)gather;  // the outputs' rows are never padded here
  float *xf = NULL, *tf = NULL;
  if (g_ort->GetTensorMutableData(o->v[0], (void **)&xf) || g_ort->GetTensorMutableData(o->v[1], (void **)&tf))
    return;
  const float *spec[4], *wave[2];
  for (int i = 0; i < 4; i++) spec[i] = xf + (size_t)(4 * src + i) * SPEC_PLANE;
  for (int i = 0; i < 2; i++) wave[i] = tf + (size_t)(2 * src + i) * FOLD;
  fn(ctx, spec, BINS, wave);
}

void model_release(model_out *o) {
  if (!o) return;
  for (int i = 0; i < 2; i++)
    if (o->v[i]) g_ort->ReleaseValue(o->v[i]);
  free(o);
}

// ------------------------------------------------------------------------------------------------
// The cache in Opus: 256 kbps (128 kbps mono), at 48 kHz, Opus's own rate (a song at another rate is resampled for it,
// and back when it's read). The file is the helper's own: "RSOPUS1\0", u32 the song's rate, channels and frames, u32
// the frames at 48 kHz, u32 the encoder's lookahead (the decoder's first samples, which come before the song's), u32
// 0; then each 20 ms packet as a u16 length and its bytes.
// ------------------------------------------------------------------------------------------------
#define OPUS_RATE 48000
#define OPUS_FRAME 960  // 20 ms
#define OPUS_HEADER 32
#define OPUS_MAX_PACKET 4000
// opus_defines.h's, which a libopus.so.0 of any version answers to
#define OPUS_APPLICATION_AUDIO 2049
#define OPUS_SET_BITRATE_REQUEST 4002
#define OPUS_GET_LOOKAHEAD_REQUEST 4027

static struct {
  void *(*encoder_create)(int32_t rate, int channels, int application, int *error);
  int (*encoder_ctl)(void *st, int request, ...);
  int32_t (*encode)(void *st, const int16_t *pcm, int frame_size, unsigned char *data, int32_t max_data_bytes);
  void (*encoder_destroy)(void *st);
  void *(*decoder_create)(int32_t rate, int channels, int *error);
  int (*decode)(void *st, const unsigned char *data, int32_t len, int16_t *pcm, int frame_size, int decode_fec);
  void (*decoder_destroy)(void *st);
  int tried, ok;
} g_opus;
static pthread_mutex_t g_opus_lock = PTHREAD_MUTEX_INITIALIZER;

static int opus_loaded(void) {
  pthread_mutex_lock(&g_opus_lock);
  if (!g_opus.tried) {
    g_opus.tried = 1;
    void *h = dlopen("libopus.so.0", RTLD_NOW | RTLD_LOCAL);
    if (h) {
      *(void **)&g_opus.encoder_create = dlsym(h, "opus_encoder_create");
      *(void **)&g_opus.encoder_ctl = dlsym(h, "opus_encoder_ctl");
      *(void **)&g_opus.encode = dlsym(h, "opus_encode");
      *(void **)&g_opus.encoder_destroy = dlsym(h, "opus_encoder_destroy");
      *(void **)&g_opus.decoder_create = dlsym(h, "opus_decoder_create");
      *(void **)&g_opus.decode = dlsym(h, "opus_decode");
      *(void **)&g_opus.decoder_destroy = dlsym(h, "opus_decoder_destroy");
      g_opus.ok = g_opus.encoder_create && g_opus.encoder_ctl && g_opus.encode && g_opus.encoder_destroy &&
                  g_opus.decoder_create && g_opus.decode && g_opus.decoder_destroy;
    }
  }
  pthread_mutex_unlock(&g_opus_lock);
  return g_opus.ok;
}

// The song's interleaved 16-bit audio at another rate: n_out frames (rs_length), NULL out of memory
static int16_t *resampled(const int16_t *pcm, uint32_t frames, uint32_t ch, uint32_t from, uint32_t to, size_t *n_out) {
  resampler r = {0};
  if (rs_init(&r, (int)from, (int)to)) return NULL;
  size_t n = rs_length(&r, frames);
  float *in = malloc((size_t)frames * sizeof(float)), *out = malloc(n * sizeof(float));
  int16_t *res = malloc(n * ch * sizeof(int16_t));
  if (in && out && res)
    for (uint32_t c = 0; c < ch; c++) {
      for (size_t i = 0; i < frames; i++) in[i] = pcm[i * ch + c];
      rs_run(&r, in, frames, out, 0, n);
      for (size_t i = 0; i < n; i++) {
        float v = rintf(out[i]);
        res[i * ch + c] = (int16_t)(v > 32767.f ? 32767.f : v < -32768.f ? -32768.f : v);
      }
    }
  rs_free(&r);
  free(in);
  free(out);
  if (!(in && out)) {
    free(res);
    return NULL;
  }
  *n_out = n;
  return res;
}

int cache_encode(const char *path, const int16_t *pcm, uint32_t frames, uint32_t ch, uint32_t rate, char *err,
                 size_t errlen) {
  if (!opus_loaded()) FAIL("no libopus.so.0 to keep it with");
  size_t n48 = frames;
  int16_t *own = NULL;
  const int16_t *src = pcm;
  if (rate != OPUS_RATE) {
    if (!(own = resampled(pcm, frames, ch, rate, OPUS_RATE, &n48))) FAIL("out of memory");
    src = own;
  }
  int e = 0;
  void *enc = g_opus.encoder_create(OPUS_RATE, (int)ch, OPUS_APPLICATION_AUDIO, &e);
  FILE *f = enc ? fopen(path, "wb") : NULL;
  int32_t skip = 0;
  if (!f) {
    if (enc) g_opus.encoder_destroy(enc);
    free(own);
    if (enc) FAIL("can't create %s", path);
    FAIL("no Opus encoder (%d)", e);
  }
  g_opus.encoder_ctl(enc, OPUS_SET_BITRATE_REQUEST, (int32_t)(ch == 1 ? 128000 : 256000));
  g_opus.encoder_ctl(enc, OPUS_GET_LOOKAHEAD_REQUEST, &skip);
  uint32_t h[6] = {rate, ch, frames, (uint32_t)n48, (uint32_t)skip, 0};
  int ok = fwrite("RSOPUS1", 1, 8, f) == 8 && fwrite(h, 4, 6, f) == 6;
  // the song, then enough silence for the decoder's delay to be passed and the last packet to be whole
  size_t total = n48 + (size_t)skip;
  int16_t frame[OPUS_FRAME * 2];
  unsigned char packet[OPUS_MAX_PACKET];
  for (size_t at = 0; ok && at < total; at += OPUS_FRAME) {
    const int16_t *p = src + at * ch;
    if (at + OPUS_FRAME > n48) {  // past the song's end: what's left of it, then zeros
      memset(frame, 0, sizeof frame);
      if (at < n48) memcpy(frame, p, (n48 - at) * ch * sizeof(int16_t));
      p = frame;
    }
    int32_t len = g_opus.encode(enc, p, OPUS_FRAME, packet, sizeof packet);
    uint16_t l16 = (uint16_t)len;
    ok = len > 0 && fwrite(&l16, 2, 1, f) == 1 && fwrite(packet, 1, (size_t)len, f) == (size_t)len;
  }
  g_opus.encoder_destroy(enc);
  free(own);
  if (fclose(f) || !ok) FAIL("Opus encoding of %s failed", path);
  return 0;
}

struct cache_reader {
  void *dec;
  uint8_t *data;  // the whole file
  size_t len, at;
  uint32_t channels, frames, given, skip;
  int16_t *all;   // at another rate than Opus's: the whole song, decoded and resampled back at the open
  int16_t buf[5760 * 2];  // a packet's frames (up to 120 ms) not yet given
  uint32_t have, used;
};

// The next packet's frames into r->buf (after the decoder's delay): 0 at the end or on an error
static uint32_t next_packet(cache_reader *r) {
  while (r->at + 2 <= r->len) {
    uint16_t l;
    memcpy(&l, r->data + r->at, 2);
    if (r->at + 2 + l > r->len) return 0;
    int n = g_opus.decode(r->dec, r->data + r->at + 2, l, r->buf, 5760, 0);
    r->at += 2 + (size_t)l;
    if (n < 0) return 0;
    uint32_t drop = r->skip < (uint32_t)n ? r->skip : (uint32_t)n;
    r->skip -= drop;
    if ((uint32_t)n > drop) {
      r->used = drop;
      return r->have = (uint32_t)n;
    }
  }
  return 0;
}

// Up to frames frames at Opus's rate, from the packets
static uint32_t read48(cache_reader *r, int16_t *out, uint32_t frames) {
  uint32_t got = 0;
  while (got < frames) {
    if (r->used >= r->have && !next_packet(r)) break;
    uint32_t n = r->have - r->used < frames - got ? r->have - r->used : frames - got;
    memcpy(out + (size_t)got * r->channels, r->buf + (size_t)r->used * r->channels, (size_t)n * r->channels * 2);
    r->used += n;
    got += n;
  }
  return got;
}

void cache_close(cache_reader *r) {
  if (!r) return;
  if (r->dec) g_opus.decoder_destroy(r->dec);
  free(r->data);
  free(r->all);
  free(r);
}

cache_reader *cache_open(const char *path, uint32_t rate, uint32_t channels, char *err, size_t errlen) {
  if (!opus_loaded()) {
    snprintf(err, errlen, "no libopus.so.0 to read %s with", path);
    return NULL;
  }
  cache_reader *r = calloc(1, sizeof *r);
  FILE *f = r ? fopen(path, "rb") : NULL;
  if (f && !fseek(f, 0, SEEK_END)) {
    long n = ftell(f);
    r->data = n > OPUS_HEADER ? malloc((size_t)n) : NULL;
    if (r->data && !fseek(f, 0, SEEK_SET) && fread(r->data, 1, (size_t)n, f) == (size_t)n) r->len = (size_t)n;
  }
  if (f) fclose(f);
  uint32_t h[6] = {0};
  if (r && r->len) memcpy(h, r->data + 8, sizeof h);
  if (!r || !r->len || memcmp(r->data, "RSOPUS1", 8) || h[0] != rate || h[1] != channels || !h[2]) {
    snprintf(err, errlen, r && r->len ? "%s doesn't fit the song" : "can't read %s", path);
    cache_close(r);
    return NULL;
  }
  int e = 0;
  r->dec = g_opus.decoder_create(OPUS_RATE, (int)channels, &e);
  r->at = OPUS_HEADER;
  r->channels = channels;
  r->frames = h[2];
  r->skip = h[4];
  if (r->dec && rate != OPUS_RATE) {  // decoded whole and taken back to the song's rate here
    int16_t *s48 = malloc((size_t)h[3] * channels * sizeof(int16_t));
    uint32_t n = s48 ? read48(r, s48, h[3]) : 0;
    size_t back = 0;
    r->all = n == h[3] ? resampled(s48, n, channels, OPUS_RATE, rate, &back) : NULL;
    free(s48);
    if (r->all && back < r->frames) r->frames = (uint32_t)back;
    if (!r->all) {
      snprintf(err, errlen, "can't decode %s", path);
      cache_close(r);
      return NULL;
    }
  }
  if (!r->dec) {
    snprintf(err, errlen, "no Opus decoder (%d)", e);
    cache_close(r);
    return NULL;
  }
  return r;
}

uint32_t cache_read(cache_reader *r, int16_t *out, uint32_t frames) {
  if (frames > r->frames - r->given) frames = r->frames - r->given;
  uint32_t n = frames;
  if (r->all)
    memcpy(out, r->all + (size_t)r->given * r->channels, (size_t)n * r->channels * 2);
  else
    n = read48(r, out, frames);
  r->given += n;
  return n;
}
