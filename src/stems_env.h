// What Song Stems' helper is started with, without the game (tests/test_stems.c): the game's environment, less what
// isn't the helper's. The helper (stems/stems_linux.c) turns the same layers off for itself too (stems_layers_off).
#ifndef STEMS_ENV_H
#define STEMS_ENV_H
#include <stdlib.h>
#include <string.h>

// Vulkan's implicit layers for a program's window and frames: overlays (MangoHud's, Steam's), capture (OBS's),
// post-processing (vkBasalt), presentation (gamescope's, the low-latency layer) and Steam's recorder of a game's
// pipelines. A layer goes into any program that starts Vulkan while the variable that turns it on is set (the first
// name; MANGOHUD=1, which `mangohud` sets for the game, is one), and not while its switch to turn it off is (the
// second), as the layers' manifests have them, unless it is named to load (below). The helper draws nothing, and in it
// MangoHud's started a thread of its own that crashed it as it ended. Vulkan's other implicit layers are left as they
// are: those that come with a GPU's driver (NVIDIA's orders the GPUs, which the helper's choice of one counts on), and
// Mesa's device-select layer, which the helper turns off for itself (stems_linux.c).
static const char *const STEMS_LAYERS[][2] = {
    {"MANGOHUD", "DISABLE_MANGOHUD"},
    {"ENABLE_VK_LAYER_VALVE_steam_overlay_1", "DISABLE_VK_LAYER_VALVE_steam_overlay_1"},
    {"OBS_VKCAPTURE", "DISABLE_OBS_VKCAPTURE"},
    {"ENABLE_VKBASALT", "DISABLE_VKBASALT"},
    {"ENABLE_GAMESCOPE_WSI", "DISABLE_GAMESCOPE_WSI"},
    {"LOW_LATENCY_LAYER", "DISABLE_LOW_LATENCY_LAYER"},
    {"ENABLE_VK_LAYER_VALVE_steam_fossilize_1", "DISABLE_VK_LAYER_VALVE_steam_fossilize_1"},
};
#define STEMS_NLAYERS (sizeof STEMS_LAYERS / sizeof *STEMS_LAYERS)
// And the variables that name layers to load, by name (VK_INSTANCE_LAYERS) or by pattern
// (VK_LOADER_LAYERS_ENABLE=*mangohud*): the loader loads a layer named in the first with its switch set all the same
// (MangoHud's with DISABLE_MANGOHUD=1, loader 1.4.350), and a layer that isn't implicit, named in either, has no
// switch.
static const char *const STEMS_LAYER_NAMES[] = {"VK_INSTANCE_LAYERS", "VK_LOADER_LAYERS_ENABLE"};
#define STEMS_NNAMES (sizeof STEMS_LAYER_NAMES / sizeof *STEMS_LAYER_NAMES)

// The variable (NAME=value) is named name
static inline int stems_env_is(const char *var, const char *name) {
  size_t n = strlen(name);
  return !strncmp(var, name, n) && var[n] == '=';
}

// The variable turns one of the layers above on or off, or names layers to load
static inline int stems_env_layer(const char *var) {
  for (size_t l = 0; l < STEMS_NLAYERS; l++)
    if (stems_env_is(var, STEMS_LAYERS[l][0]) || stems_env_is(var, STEMS_LAYERS[l][1])) return 1;
  for (size_t l = 0; l < STEMS_NNAMES; l++)
    if (stems_env_is(var, STEMS_LAYER_NAMES[l])) return 1;
  return 0;
}

// The helper's environment: env, less RS_KEY_FIFO (a test's key injector would take the game's keys), LD_PRELOAD (a
// launcher's overlay, a test's injector) and of DYLD_INSERT_LIBRARIES all but the network guard. With no_layers
// (Linux), also none of the layers above: their variables left out and their switches set, and no layer named. A new
// array of new strings, for posix_spawn; NULL out of memory.
static inline char **stems_helper_env(char *const *env, int no_layers) {
  size_t n = 0;
  while (env[n]) n++;
  char **out = calloc(n + (no_layers ? STEMS_NLAYERS : 0) + 1, sizeof *out);
  if (!out) return NULL;
  size_t k = 0;
  for (size_t i = 0; i < n; i++) {
    const char *v = env[i];
    if (stems_env_is(v, "RS_KEY_FIFO") || stems_env_is(v, "LD_PRELOAD")) continue;
    if (stems_env_is(v, "DYLD_INSERT_LIBRARIES")) {
      const char *libs = v + 22, *g = strstr(libs, "libnetguard.dylib");
      if (!g) continue;
      const char *s = g;
      while (s > libs && s[-1] != ':') s--;
      size_t len = (size_t)(g + strlen("libnetguard.dylib") - s);
      char *d = malloc(22 + len + 1);
      if (d) {
        memcpy(d, "DYLD_INSERT_LIBRARIES=", 22);
        memcpy(d + 22, s, len);
        d[22 + len] = 0;
        out[k++] = d;
      }
      continue;
    }
    if (no_layers && stems_env_layer(v)) continue;
    if ((out[k] = strdup(v))) k++;
  }
  for (size_t l = 0; no_layers && l < STEMS_NLAYERS; l++) {
    size_t len = strlen(STEMS_LAYERS[l][1]);
    char *d = malloc(len + 3);
    if (d) {
      memcpy(d, STEMS_LAYERS[l][1], len);
      memcpy(d + len, "=1", 3);
      out[k++] = d;
    }
  }
  return out;
}

static inline void stems_env_free(char **env) {
  for (char **p = env; p && *p; p++) free(*p);
  free(env);
}

// The same for the helper's own environment, however it was started (stems_linux.c's platform_init): the layers'
// variables taken out and their switches set, and no layer named. Before any thread, as setenv and unsetenv must be,
// and before Vulkan is opened, which reads them.
static inline void stems_layers_off(void) {
  for (size_t l = 0; l < STEMS_NLAYERS; l++) {
    unsetenv(STEMS_LAYERS[l][0]);
    setenv(STEMS_LAYERS[l][1], "1", 1);
  }
  for (size_t l = 0; l < STEMS_NNAMES; l++) unsetenv(STEMS_LAYER_NAMES[l]);
}
#endif
