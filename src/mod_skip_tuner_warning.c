// Skip Tuner Warning (not in RSMods): skipping the tuner goes straight on to the song, without the game's warning
// (RS2SkipTuner: "If your guitar is not in tune, Rocksmith will not detect your playing correctly. ... Are you sure you
// want to continue without tuning?", then Yes or No).
//
// The game has a switch for it that nothing in the game sets: on the tuner's skip (input 172, InputTunerSkip) the
// tuner and the multiplayer tuner read the profile option DontShowSkipTunerWarning (Mac: 0x10054b048 and the
// multiplayer one 0x1008ac040, profile_option_bool: the profile's Options.<name>) and, when it is true, skip at once;
// only otherwise do they show the warning (0x10054b0ad, 0x1008ac34b: the only two places it is shown).
//
// So, as More Song Lists does (mod_song_lists.c), on the game's first frame, before the game reads a profile, every
// profile of the save folder in use gets Options.DontShowSkipTunerWarning true, and the game keeps it as its own. Off,
// the option is taken out again where it is (the game's own default: the warning). A profile is written only when it
// changes. Both take effect from the game's next start: the game reads a profile once.
#include <stdio.h>
#include <stdlib.h>

#include "rsmods.h"

#define OPTION "DontShowSkipTunerWarning"
#define MAX_PROFILES 64

static void apply(const char *folder, const char *name, const uint8_t key[32], int on) {
  size_t n = 0;
  uint8_t *data = rsm_profile_read(folder, name, &n);
  char *json = data ? rsm_profiles_decode(data, n, key) : NULL, *edited = NULL;
  int was;
  if (!json) {
    if (on) rsm_log("skip tuner warning: %s can't be read", name);
    goto done;
  }
  if (!(edited = rsm_profile_option_edit(json, OPTION, on, &was))) {
    if (was == -2 && on) rsm_log("skip tuner warning: %s has no options", name);
    goto done;
  }
  if (!rsm_profile_write(folder, name, data, edited, key)) {
    fprintf(stderr, "[rsmods] skip tuner warning: couldn't write %s/%s: it stays as it was\n", folder, name);
    goto done;
  }
  rsm_log("skip tuner warning: %s: the warning is %s", name, on ? "off" : "back");
done:
  free(edited);
  free(json);
  free(data);
}

static void tick(void) {
  static int done;
  if (done) return;
  done = 1;  // on the first frame only: before the game reads a profile, which it then saves with the option
  int on = rsm_on("SkipTunerWarning");
  uint64_t a = RC_ADDR(key_profile);
  if (!a) {
    if (on)
      fprintf(stderr, "[rsmods] skip tuner warning: the profiles' key isn't known on %s: the warning stays\n",
              rc_target());
    return;
  }
  char folder[1024];
  unsigned long long account;
  if (!rsm_save_folder(folder, sizeof folder, &account)) {
    if (on) rsm_log("skip tuner warning: no save folder found");
    return;
  }
  static char names[MAX_PROFILES][256];  // listed first: the folder changes as they are written
  int np = rsm_profiles_files(folder, names, MAX_PROFILES);
  for (int i = 0; i < np; i++) apply(folder, names[i], (const uint8_t *)(uintptr_t)RC_A(a), on);
}

const rsm_mod rsm_mod_skip_tuner_warning = {"skip_tuner_warning", tick, NULL, NULL, NULL};
