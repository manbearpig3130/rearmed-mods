// RSMods: start Rocksmith on a secondary monitor (LaunchOnExternalMonitor.cpp). With SecondaryMonitor = on the game's
// window moves, once, as soon as it is there, to [Mod Settings] SecondaryMonitorXPosition, SecondaryMonitorYPosition: the
// top left corner of the screen to use, as Windows has it (from the top left of the main screen, down). RSMods' app fills
// these in from the screen picked; the Mac app does the same, in points.
//
// RS Re-ARMed's window: a titled window, or in full screen a borderless one the size of the screen (rsp_shell.m,
// goFullScreen). A window goes with its top left corner to the point; a full screen one fills the screen the point is on.
// AppKit wants the main thread: the move is sent there.
//
// On Linux the window is SDL's (RS Re-ARMed's linux/src/shell.c), and SDL's calls are found by name in the program, on
// the thread the shell runs the game's frames and its window on, which is the one the mods' tick is on. Full screen
// is set to go to the screen the point is on (SDL_SetWindowFullscreenMode with that screen's desktop mode), now if
// the window is in it, and whenever the game goes to it later. A window moves there where the desktop lets a program
// place its windows: X11 does; Wayland places them itself, and there only full screen goes to that screen. The point
// is in the desktop's coordinates (logical pixels on Wayland), from the top left of SDL's primary screen.
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdatomic.h>
#include <stdlib.h>

#include <CoreGraphics/CGGeometry.h>

#include "rsmods.h"

typedef struct {
  double x, y;  // top left, y down from the top of the main screen
} target;

static atomic_int g_moved;  // sent (the main thread sets it back if there was nothing to move yet)

static id msg(id obj, const char *sel) { return ((id (*)(id, SEL))objc_msgSend)(obj, sel_registerName(sel)); }
static unsigned long msg_ul(id obj, const char *sel) {
  return ((unsigned long (*)(id, SEL))objc_msgSend)(obj, sel_registerName(sel));
}
static CGRect frame_of(id obj) { return ((CGRect (*)(id, SEL))objc_msgSend)(obj, sel_registerName("frame")); }
static id at(id array, unsigned long i) {
  return ((id (*)(id, SEL, unsigned long))objc_msgSend)(array, sel_registerName("objectAtIndex:"), i);
}

// The game's window: the largest visible one
static id game_window(void) {
  id app = msg((id)objc_getClass("NSApplication"), "sharedApplication");
  id windows = app ? msg(app, "windows") : nil;
  unsigned long n = windows ? msg_ul(windows, "count") : 0;
  id best = nil;
  double area = 0;
  for (unsigned long i = 0; i < n; i++) {
    id w = at(windows, i);
    if (!((BOOL (*)(id, SEL))objc_msgSend)(w, sel_registerName("isVisible"))) continue;
    CGRect f = frame_of(w);
    if (f.size.width * f.size.height > area) area = f.size.width * f.size.height, best = w;
  }
  return best;
}

static void move_window(void *ctx) {
  target *t = ctx;
  id w = game_window();
  id screens = msg((id)objc_getClass("NSScreen"), "screens");
  unsigned long n = screens ? msg_ul(screens, "count") : 0;
  if (!w || !n) {
    rsm_log("secondary monitor: no window or screen yet");
    g_moved = 0;  // try again
    free(t);
    return;
  }
  // AppKit's screen coordinates start at the bottom left of the main screen (the first), y up
  double top = frame_of(at(screens, 0)).size.height;
  CGPoint p = {t->x, top - t->y};
  id screen = nil;
  for (unsigned long i = 0; i < n && !screen; i++) {
    CGRect s = frame_of(at(screens, i));
    if (p.x >= s.origin.x && p.x < s.origin.x + s.size.width && p.y > s.origin.y && p.y <= s.origin.y + s.size.height)
      screen = at(screens, i);
  }
  int full = !(msg_ul(w, "styleMask") & 1);  // not titled: RS Re-ARMed's full screen
  if (full && screen) {
    CGRect s = frame_of(screen);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(w, sel_registerName("setFrame:display:"), s, YES);
    rsm_log("secondary monitor: full screen on the screen at %.0f, %.0f (%.0f x %.0f)", t->x, t->y, s.size.width,
            s.size.height);
  } else {
    ((void (*)(id, SEL, CGPoint))objc_msgSend)(w, sel_registerName("setFrameTopLeftPoint:"), p);
    rsm_log("secondary monitor: window at %.0f, %.0f%s", t->x, t->y, screen ? "" : " (on no screen)");
  }
  free(t);
}

static void tick(void) {
  if (g_moved || !rsm_on("SecondaryMonitor") || !*rsm_menu()) return;
  target *t = malloc(sizeof *t);
  if (!t) return;
  t->x = (double)rsm_long("SecondaryMonitorXPosition", 0);
  t->y = (double)rsm_long("SecondaryMonitorYPosition", 0);
  g_moved = 1;
  dispatch_async_f(dispatch_get_main_queue(), t, move_window);
}

const rsm_mod rsm_mod_secondary_monitor = {"secondary_monitor", tick, NULL, NULL, NULL};

#else  // Linux: SDL 3's window
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "rsmods.h"

typedef struct SDL_Window SDL_Window;
typedef struct SDL_DisplayMode SDL_DisplayMode;  // (only passed on)
typedef uint32_t SDL_DisplayID;
typedef struct {
  int x, y, w, h;
} SDL_Rect;
#define SDL_WINDOW_FULLSCREEN 0x1ull

static struct {
  SDL_Window **(*windows)(int *);
  SDL_DisplayID *(*displays)(int *);
  SDL_DisplayID (*primary)(void);
  bool (*bounds)(SDL_DisplayID, SDL_Rect *);
  const char *(*display_name)(SDL_DisplayID);
  const SDL_DisplayMode *(*desktop_mode)(SDL_DisplayID);
  bool (*set_fullscreen_mode)(SDL_Window *, const SDL_DisplayMode *);
  bool (*set_position)(SDL_Window *, int, int);
  uint64_t (*flags)(SDL_Window *);
  const char *(*video_driver)(void);
  void (*free)(void *);
} sdl;

static int find_sdl(void) {
#define FIND(field, name) (sdl.field = (__typeof__(sdl.field))dlsym(RTLD_DEFAULT, name)) != NULL
  return FIND(windows, "SDL_GetWindows") && FIND(displays, "SDL_GetDisplays") && FIND(primary, "SDL_GetPrimaryDisplay") &&
         FIND(bounds, "SDL_GetDisplayBounds") && FIND(display_name, "SDL_GetDisplayName") &&
         FIND(desktop_mode, "SDL_GetDesktopDisplayMode") && FIND(set_fullscreen_mode, "SDL_SetWindowFullscreenMode") &&
         FIND(set_position, "SDL_SetWindowPosition") && FIND(flags, "SDL_GetWindowFlags") &&
         FIND(video_driver, "SDL_GetCurrentVideoDriver") && FIND(free, "SDL_free");
#undef FIND
}

// The screen whose bounds hold (x, y), or 0
static SDL_DisplayID screen_at(int x, int y, SDL_Rect *where) {
  int n = 0;
  SDL_DisplayID *list = sdl.displays(&n), found = 0;
  for (int i = 0; list && i < n && !found; i++) {
    SDL_Rect r;
    if (sdl.bounds(list[i], &r) && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) found = list[i], *where = r;
  }
  if (list) sdl.free(list);
  return found;
}

static void tick(void) {
  static int done, looked, have;
  if (done || !rsm_on("SecondaryMonitor") || !*rsm_menu()) return;
  if (!looked++ && !(have = find_sdl())) rsm_log("secondary monitor: SDL's window calls are not in this program");
  done = 1;
  if (!have) return;
  int n = 0;
  SDL_Window **list = sdl.windows(&n), *w = list && n ? list[0] : NULL;  // the shell's one window
  if (list) sdl.free(list);
  SDL_Rect main_r, r;
  if (!w || !sdl.bounds(sdl.primary(), &main_r)) {
    rsm_log("secondary monitor: no window or screen yet");
    done = 0;  // try again
    return;
  }
  int x = main_r.x + (int)rsm_long("SecondaryMonitorXPosition", 0), y = main_r.y + (int)rsm_long("SecondaryMonitorYPosition", 0);
  SDL_DisplayID screen = screen_at(x, y, &r);
  int full = (sdl.flags(w) & SDL_WINDOW_FULLSCREEN) != 0;
  const char *driver = sdl.video_driver();
  int wayland = driver && !strcmp(driver, "wayland");
  if (screen) {
    const char *name = sdl.display_name(screen);
    sdl.set_fullscreen_mode(w, sdl.desktop_mode(screen));
    rsm_log("secondary monitor: full screen goes to %s at %d, %d (%d x %d)%s", name ? name : "the screen", r.x - main_r.x,
            r.y - main_r.y, r.w, r.h, full ? ", now" : ", when the game goes to it");
  }
  if (!screen && full) rsm_log("secondary monitor: no screen at %d, %d: full screen stays where it is", x - main_r.x, y - main_r.y);
  if (!full) {
    if (wayland)
      rsm_log("secondary monitor: on Wayland the desktop places windows itself: the window stays where it is");
    else {
      sdl.set_position(w, x, y);
      rsm_log("secondary monitor: window at %d, %d%s", x - main_r.x, y - main_r.y, screen ? "" : " (on no screen)");
    }
  }
}

const rsm_mod rsm_mod_secondary_monitor = {"secondary_monitor", tick, NULL, NULL, NULL};
#endif
