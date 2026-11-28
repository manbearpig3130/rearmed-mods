// What the library asks of the system the game runs on, for Linux, where the shared sources have AppKit and Core
// Audio on the Mac: the modifier keys, and the mods that are a Mac feature as they stand.
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

#include "rsmods.h"

// The modifier keys, from the window library the game's shell is built on (SDL 3, found by name in the program):
// SDL_GetModState's bits for either Shift (1, 2) and either Ctrl (0x40, 0x80).
static unsigned modifiers(void) {
  static uint16_t (*state)(void);
  static int looked;
  if (!looked++) state = (uint16_t (*)(void))dlsym(RTLD_DEFAULT, "SDL_GetModState");
  return state ? state() : 0;
}
int rsm_ctrl_down(void) { return (modifiers() & 0x00c0) != 0; }
int rsm_shift_down(void) { return (modifiers() & 0x0003) != 0; }

// A mod that is not on Linux yet says so once, when its switch is on, and does nothing.
static void not_here(const char *setting, const char *what, int *said) {
  if (*said || !rsm_on(setting)) return;
  *said = 1;
  fprintf(stderr, "[rsmods] %s is on in RSMods.ini: %s is not in the Linux build yet\n", setting, what);
}

// Sunlight changes the picture with a Core Image filter on the Mac window's layer (src/mod_sunlight.c).
static void sunlight_tick(void) {
  static int said;
  not_here("Sunlight", "Sunlight", &said);
}
int rsm_sunlight_hides_venue(void) { return 0; }
const rsm_mod rsm_mod_sunlight = {"sunlight", sunlight_tick, NULL, NULL, NULL};

// Secondary Monitor moves the Mac shell's window with AppKit (src/mod_secondary_monitor.c).
static void secondary_monitor_tick(void) {
  static int said;
  not_here("SecondaryMonitor", "Secondary Monitor", &said);
}
const rsm_mod rsm_mod_secondary_monitor = {"secondary_monitor", secondary_monitor_tick, NULL, NULL, NULL};

// Override Input Volume sets a device's input volume with Core Audio (src/mod_input_volume.c).
static void input_volume_tick(void) {
  static int said;
  not_here("OverrideInputVolumeEnabled", "Override Input Volume", &said);
}
const rsm_mod rsm_mod_input_volume = {"input_volume", input_volume_tick, NULL, NULL, NULL};
