// RSMods: More Song Lists (its app's Profile Edits: Add New SongList and Remove Newest SongList, UI.cs). A profile keeps
// its song lists in SongListsRoot.SongLists, an array of the lists' song keys; the game makes six. Most of the game sizes
// itself from that array (RSMods' ExtraSongLists.hpp): Learn a Song's and Song Arcade's filters, the song list editor
// and adding songs to a list, and the names (song_list_name, Custom Song List Titles). RSMods' app adds an empty list
// to the profile chosen, or removes the newest, from 6 up to 20.
//
// Here the library does it, as the app can't read the profiles (they are encrypted with the game's key). With
// MoreSongLists on, every profile of the save folder in use (rsmods_profiles.c) gets [Mod Settings] NumberOfSongLists
// lists (6 to 20) on the game's first frame, before the game reads a profile: empty lists are added after the last;
// lists past the number are removed from the end while they're empty, and a list with songs stays (RSMods' app
// removes the newest whatever it has). A profile is written only when it changes, as the game writes one
// (rsm_profiles_encode), and only once the new file decodes to the edited JSON: to a new file in the save folder,
// renamed over the profile. The game then has the lists, and saves them as its own. Off, nothing is changed: the
// lists stay as they are. Non-Stop Play offers the first six only (README: Not on macOS yet).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rsmods.h"

#define MIN_LISTS 6
#define MAX_LISTS 20
#define MAX_PROFILES 64

static void apply(const char *folder, const char *name, const uint8_t key[32], int want) {
  size_t n = 0;
  uint8_t *data = rsm_profile_read(folder, name, &n);
  char *json = data ? rsm_profiles_decode(data, n, key) : NULL, *edited = NULL;
  int had, now;
  if (!json) {
    rsm_log("more song lists: %s can't be read", name);
    goto done;
  }
  if (!(edited = rsm_song_lists_edit(json, want, &had, &now))) {
    if (had < 0)
      rsm_log("more song lists: %s has no song lists", name);
    else if (had > want)
      rsm_log("more song lists: %s keeps %d song lists: the lists after %d have songs", name, had, want);
    goto done;
  }
  if (!rsm_profile_write(folder, name, data, edited, key)) {
    fprintf(stderr, "[rsmods] more song lists: couldn't write %s/%s: it stays as it was\n", folder, name);
    goto done;
  }
  if (now != want)
    rsm_log("more song lists: %s has %d song lists (was %d): the lists after %d have songs", name, now, had, want);
  else
    rsm_log("more song lists: %s has %d song lists (was %d)", name, now, had);
done:
  free(edited);
  free(json);
  free(data);
}

static void tick(void) {
  static int done;
  if (done) return;
  done = 1;  // on the first frame only: before the game reads a profile, which it then saves with the lists
  if (!rsm_on("MoreSongLists")) return;
  const char *v = rsm_get("Mod Settings", "NumberOfSongLists");
  int want = v ? atoi(v) : MIN_LISTS;
  want = want < MIN_LISTS ? MIN_LISTS : want > MAX_LISTS ? MAX_LISTS : want;
  uint64_t a = RC_ADDR(key_profile);
  if (!a) {
    fprintf(stderr, "[rsmods] more song lists: the profiles' key isn't known on %s: the lists stay as they are\n",
            rc_target());
    return;
  }
  char folder[1024];
  unsigned long long account;
  if (!rsm_save_folder(folder, sizeof folder, &account)) {
    rsm_log("more song lists: no save folder found");
    return;
  }
  static char names[MAX_PROFILES][256];  // listed first: the folder changes as they are written
  int np = rsm_profiles_files(folder, names, MAX_PROFILES);
  for (int i = 0; i < np; i++) apply(folder, names[i], (const uint8_t *)(uintptr_t)RC_A(a), want);
}

const rsm_mod rsm_mod_song_lists = {"song_lists", tick, NULL, NULL, NULL};
