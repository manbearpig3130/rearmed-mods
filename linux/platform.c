// What the library asks of the system the game runs on, for Linux, where the shared sources have AppKit on the Mac:
// the modifier keys. (Sunlight, Secondary Monitor and Override Input Volume have their Linux halves in their own
// sources.)
#include <dlfcn.h>
#include <stdint.h>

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
