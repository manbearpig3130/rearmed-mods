// Tone Host's view of a song ahead of the game: which tone each of an arrangement's five slots has, from its manifest,
// as the knobs the game sets when the tone starts. With the changes' times (the loaded song has them: sng_song_tones)
// the host has a tone ready before its place and plays it a little early. Without the game (tests/test_song_plan.c).
#ifndef SONG_PLAN_H
#define SONG_PLAN_H

#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { SONG_PLAN_SLOTS = 5, SONG_PLAN_GEAR = 3072 };  // Tone_Base, Tone_A to Tone_D; a tone's knobs as text

typedef struct {
  int max_difficulty;                              // MaxPhraseDifficulty: the song's levels are one more; -1 without
  char gear[SONG_PLAN_SLOTS][SONG_PLAN_GEAR];      // " Knob=value ... @chain=Gear,Gear" as Tone Host sends a tone; "" an empty slot
} song_plan;

// The knobs Tone Host passes on, of all the game sets by name
static inline int song_plan_is_gear(const char *n) {
  static const char *const prefixes[] = {"Amp_", "Bass_", "DI_", "Pedal_", "Rack_", "Meter_Tone_Balance_Return", NULL};
  for (int i = 0; prefixes[i]; i++)
    if (!strncmp(n, prefixes[i], strlen(prefixes[i]))) return 1;
  return 0;
}

// An arrangement's manifest: 1 and its slots, or 0 when it has no tone for Tone_Base. A slot's tone is the entry of
// "Tones" with that Key: every KnobValues of its GearList, its Volume as Meter_Tone_Balance_Return, and as @chain the
// gear of its GearList in the order the signal goes through it, which the game never says as it sets a tone.
int song_plan_parse(const char *json, song_plan *out);

// A song's changes (count of a time and a slot, in its order) as "planat TIME:SLOT ..." lines of at most `line_max`
// bytes with their newline (the host adds each to the plan; a FIFO takes up to PIPE_BUF, 512, in one write), then
// "planend\n", appended at out + *len. A change to a slot past Tone_D is passed over. 1, or 0 and out as it was when
// they don't all fit (no plan rather than a plan with its end cut).
static inline int song_plan_changes(char *out, size_t n, size_t *len, const float *at, const int *slot, int count,
                                    size_t line_max) {
  static const char head[] = "planat", tail[] = "\nplanend\n";
  size_t k = *len, line = k;
  if (k + sizeof head + sizeof tail > n || line_max < sizeof head + 24) return 0;
  memcpy(out + k, head, sizeof head);
  k += sizeof head - 1;
  for (int i = 0; i < count; i++) {
    if (slot[i] < 0 || slot[i] >= SONG_PLAN_SLOTS) continue;
    char item[48];
    const int w = snprintf(item, sizeof item, " %.3f:%d", at[i], slot[i]);
    if (w <= 0 || (size_t)w >= sizeof item) continue;  // no time a song has
    const int wrap = k - line + (size_t)w + 1 > line_max;
    if (k + (wrap ? sizeof head : 0) + (size_t)w + sizeof tail > n) {
      out[*len] = 0;
      return 0;
    }
    if (wrap) {
      out[k++] = '\n';
      line = k;
      memcpy(out + k, head, sizeof head - 1);
      k += sizeof head - 1;
    }
    memcpy(out + k, item, (size_t)w + 1);
    k += (size_t)w;
  }
  memcpy(out + k, tail, sizeof tail);
  *len = k + sizeof tail - 1;
  return 1;
}

#endif
