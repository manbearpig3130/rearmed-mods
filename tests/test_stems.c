// Song Stems' mix of a block and its search for a song's .wem (src/stems_mix.h), and its helper's environment
// (src/stems_env.h)
#include <math.h>
#include "../src/stems_env.h"
#include "../src/stems_mix.h"
#include "check.h"

static int count(char **env, const char *var) {
  int n = 0;
  for (char **p = env; p && *p; p++) n += !strcmp(*p, var);
  return n;
}

static int named(char **env, const char *name) {
  int n = 0;
  for (char **p = env; p && *p; p++) n += stems_env_is(*p, name);
  return n;
}

int main(void) {
  // gain 0 is the backing, gain 1 the song; the ramp moves by step a frame and stops at the target
  int16_t pcm[8] = {1000, -1000, 1000, -1000, 1000, -1000, 1000, -1000}, back[8] = {0};
  float g = 0.f;
  stems_mix(pcm, back, 4, 2, &g, 0.f, 0.1f);
  CHECK(pcm[0] == 0 && pcm[7] == 0 && g == 0.f);
  int16_t song[8] = {1000, -1000, 1000, -1000, 1000, -1000, 1000, -1000};
  g = 1.f;
  stems_mix(song, back, 4, 2, &g, 1.f, 0.1f);
  CHECK(song[0] == 1000 && song[7] == -1000 && g == 1.f);
  int16_t ramp[8] = {1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000};
  g = 1.f;
  stems_mix(ramp, back, 4, 2, &g, 0.f, 0.25f);
  CHECK(ramp[0] == 750 && ramp[1] == 750 && ramp[2] == 500 && ramp[6] == 0 && g == 0.f);
  int16_t up[2] = {1000, 1000};
  g = 0.f;
  stems_mix(up, back, 1, 2, &g, 0.3f, 1.f);  // a step past the target stops at it
  CHECK(up[0] == 300 && fabsf(g - 0.3f) < 1e-6f);
  int16_t loud[2] = {32767, -32768}, b2[2] = {-32768, 32767};
  g = 1.f;
  stems_mix(loud, b2, 1, 2, &g, 1.f, 0.f);
  CHECK(loud[0] == 32767 && loud[1] == -32768);
  int16_t half[2] = {101, -101}, b3[2] = {0, 0};
  g = 0.5f;
  stems_mix(half, b3, 1, 2, &g, 0.5f, 0.f);  // rounds to the nearest, away from zero at a half
  CHECK(half[0] == 51 && half[1] == -51);

  CHECK(stems_wem_id("audio/mac/123732889.wem") == 123732889u);
  CHECK(stems_wem_id("audio/windows/525916663.wem") == 525916663u);
  CHECK(stems_wem_id("audio/mac/song_x.wem") == 0);
  CHECK(stems_wem_id("audio/mac/x12.wem") == 0);
  CHECK(stems_wem_id("audio/mac/123.bnk") == 0);
  CHECK(stems_wem_id("audio/mac/99999999999.wem") == 0);
  CHECK(stems_wem_id("123.wem") == 123u);

  uint8_t bank[] = {'B', 'K', 'H', 'D', 0x79, 0xbd, 0x5f, 0x07, 0, 0x99, 0x16, 0x41, 0x02};
  uint32_t ids[] = {44700311u, 0x075fbd79u, 1u};  // the second's bytes are in the bank, little-endian
  CHECK(stems_bank_wem(bank, sizeof bank, ids, NULL, 3) == 1);
  uint32_t none[] = {5u, 6u};
  CHECK(stems_bank_wem(bank, sizeof bank, none, NULL, 2) == -1);
  uint32_t two[] = {0x075fbd79u, 0x02411699u};
  uint64_t sizes[] = {100, 5000};
  CHECK(stems_bank_wem(bank, sizeof bank, two, sizes, 2) == 1);
  CHECK(stems_bank_wem(bank, sizeof bank, two, NULL, 2) == 0);
  // the gate: out once the backing is lead ahead (or complete), back when less than margin ahead, out again at lead
  int on = 0;
  float lv = 0.f;
  CHECK(stems_gate(0, 100, 50, 10000, 1000, 10, 0.2f, &on, &lv) == 0 && on == 0);  // not written yet
  CHECK(stems_gate(0, 100, 500, 10000, 1000, 10, 0.2f, &on, &lv) == 1 && on == 0 && lv == 1.f);  // 400 ahead: not yet
  CHECK(stems_gate(0, 100, 1100, 10000, 1000, 10, 0.2f, &on, &lv) == 1 && on == 1 && fabsf(lv - 0.2f) < 1e-6f);
  CHECK(stems_gate(1000, 100, 1600, 10000, 1000, 10, 0.2f, &on, &lv) == 1 && on == 1);  // 500 ahead: stays out
  CHECK(stems_gate(1500, 100, 1605, 10000, 1000, 10, 0.2f, &on, &lv) == 1 && on == 0 && lv == 1.f);  // 5: comes back
  CHECK(stems_gate(1600, 100, 2000, 10000, 1000, 10, 0.2f, &on, &lv) == 1 && on == 0);  // 300 ahead: not yet again
  CHECK(stems_gate(1700, 100, 2800, 10000, 1000, 10, 0.2f, &on, &lv) == 1 && on == 1);  // 1000 ahead: out again
  CHECK(stems_gate(9950, 50, 10000, 10000, 1000, 10, 0.2f, &on, &lv) == 1 && on == 1);  // complete: out to the end
  on = 0;
  CHECK(stems_gate(9000, 100, 10000, 10000, 1000, 10, 0.2f, &on, &lv) == 1 && on == 1);  // complete: out at once
  CHECK(stems_gate(10000, 100, 10000, 10000, 1000, 10, 0.2f, &on, &lv) == 0 && on == 0);  // past the end
  on = 1;
  CHECK(stems_gate(5000, 100, 3000, 10000, 1000, 10, 0.2f, &on, &lv) == 0 && on == 0);  // a jump past what is written

  // the helper's environment: as `mangohud --dlsym` starts the game, with a launcher's and a test's additions
  char *game[] = {"HOME=/home/p",
                  "MANGOHUD=1",
                  "MANGOHUD_CONFIG=read_cfg,gpu_stats=0",
                  "LD_PRELOAD=/usr/$LIB/mangohud/libMangoHud_shim.so",
                  "RS_KEY_FIFO=/tmp/k",
                  "DYLD_INSERT_LIBRARIES=/x/libkeys.dylib:/y/libnetguard.dylib:/z/libother.dylib",
                  "ENABLE_VK_LAYER_VALVE_steam_overlay_1=1",
                  "OBS_VKCAPTURE=1",
                  "ENABLE_VKBASALT=1",
                  "DISABLE_MANGOHUD=0",
                  "VK_INSTANCE_LAYERS=VK_LAYER_MESA_overlay",
                  "VK_LOADER_LAYERS_ENABLE=*mangohud*",
                  "NODEVICE_SELECT=1",
                  "DRI_PRIME=1",
                  "__NV_PRIME_RENDER_OFFLOAD=1",
                  "VK_LOADER_DEBUG=error",
                  "MANGOHUDX=1",
                  "RS_NATIVE_HOME=/home/p/.local/share/rs-rearmed",
                  "RS_STEMS_GPU=shared",
                  "XDG_CACHE_HOME=/home/p/.cache",
                  "VK_DRIVER_FILES=/x.json",
                  "CUDA_VISIBLE_DEVICES=0",
                  NULL};
  char **e = stems_helper_env(game, 1);
  CHECK(e != NULL);
  CHECK(named(e, "MANGOHUD") == 0 && named(e, "LD_PRELOAD") == 0 && named(e, "RS_KEY_FIFO") == 0);
  CHECK(named(e, "ENABLE_VK_LAYER_VALVE_steam_overlay_1") == 0 && named(e, "OBS_VKCAPTURE") == 0);
  CHECK(named(e, "ENABLE_VKBASALT") == 0);
  CHECK(named(e, "VK_INSTANCE_LAYERS") == 0 && named(e, "VK_LOADER_LAYERS_ENABLE") == 0);
  for (size_t l = 0; l < STEMS_NNAMES; l++) CHECK(named(e, STEMS_LAYER_NAMES[l]) == 0);
  for (size_t l = 0; l < STEMS_NLAYERS; l++) {  // each layer's switch, once, set to turn it off
    char off[128];
    snprintf(off, sizeof off, "%s=1", STEMS_LAYERS[l][1]);
    CHECK(count(e, off) == 1 && named(e, STEMS_LAYERS[l][1]) == 1);
  }
  CHECK(count(e, "DYLD_INSERT_LIBRARIES=/y/libnetguard.dylib") == 1);
  CHECK(count(e, "HOME=/home/p") == 1 && count(e, "NODEVICE_SELECT=1") == 1 && count(e, "DRI_PRIME=1") == 1);
  CHECK(count(e, "__NV_PRIME_RENDER_OFFLOAD=1") == 1 && count(e, "VK_LOADER_DEBUG=error") == 1);
  CHECK(count(e, "MANGOHUD_CONFIG=read_cfg,gpu_stats=0") == 1 && count(e, "MANGOHUDX=1") == 1);
  CHECK(count(e, "RS_NATIVE_HOME=/home/p/.local/share/rs-rearmed") == 1);
  CHECK(count(e, "RS_STEMS_GPU=shared") == 1 && count(e, "XDG_CACHE_HOME=/home/p/.cache") == 1);
  CHECK(count(e, "VK_DRIVER_FILES=/x.json") == 1 && count(e, "CUDA_VISIBLE_DEVICES=0") == 1);
  int n = 0;
  while (e && e[n]) n++;
  CHECK(n == 13 + (int)STEMS_NLAYERS);  // the 13 kept and the switches
  stems_env_free(e);
  // the Mac's: the layers are Linux's, and its environment keeps them as they are
  e = stems_helper_env(game, 0);
  CHECK(e != NULL && count(e, "MANGOHUD=1") == 1 && count(e, "DISABLE_MANGOHUD=0") == 1);
  CHECK(count(e, "VK_INSTANCE_LAYERS=VK_LAYER_MESA_overlay") == 1 && count(e, "RS_STEMS_GPU=shared") == 1);
  CHECK(named(e, "LD_PRELOAD") == 0 && named(e, "RS_KEY_FIFO") == 0 && named(e, "DISABLE_VKBASALT") == 0);
  CHECK(count(e, "DYLD_INSERT_LIBRARIES=/y/libnetguard.dylib") == 1);
  stems_env_free(e);
  char *plain[] = {"DYLD_INSERT_LIBRARIES=/x/libkeys.dylib", "PATH=/usr/bin", NULL};  // no guard: none of it
  e = stems_helper_env(plain, 1);
  CHECK(e != NULL && named(e, "DYLD_INSERT_LIBRARIES") == 0 && count(e, "PATH=/usr/bin") == 1);
  stems_env_free(e);
  // the helper's own, however it was started (stems_linux.c's platform_init): the same layers off, the same names gone
  setenv("MANGOHUD", "1", 1);
  setenv("DISABLE_MANGOHUD", "0", 1);
  setenv("OBS_VKCAPTURE", "1", 1);
  setenv("VK_INSTANCE_LAYERS", "VK_LAYER_MANGOHUD_overlay_x86_64", 1);
  setenv("VK_LOADER_LAYERS_ENABLE", "*mangohud*", 1);
  setenv("RS_STEMS_GPU", "shared", 1);
  setenv("VK_DRIVER_FILES", "/x.json", 1);
  stems_layers_off();
  CHECK(!getenv("MANGOHUD") && !getenv("OBS_VKCAPTURE"));
  CHECK(!getenv("VK_INSTANCE_LAYERS") && !getenv("VK_LOADER_LAYERS_ENABLE"));
  for (size_t l = 0; l < STEMS_NLAYERS; l++) {
    const char *off = getenv(STEMS_LAYERS[l][1]);
    CHECK(off && !strcmp(off, "1") && !getenv(STEMS_LAYERS[l][0]));
  }
  CHECK(getenv("RS_STEMS_GPU") && !strcmp(getenv("RS_STEMS_GPU"), "shared"));
  CHECK(getenv("VK_DRIVER_FILES") && !strcmp(getenv("VK_DRIVER_FILES"), "/x.json"));
  return check_done("stems");
}
