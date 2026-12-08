// Seven-String Guitar (seven.h): extended tones, the pure part (tests/test_seven_tones.c); the game side is
// seven_tones.c. A port of rs-extended-range's tones26 (github.com/SomeeName/rs-extended-range, MIT, by SomeeName:
// src/features/tones/, 1.0.0-beta.7).
//
// A chart's tone changes are {float time; u32 id} in the SNG; the stock game knows ids 0..3 (Tone_A..Tone_D) and the
// Base tone. An extended chart names up to 22 more tones in its manifest (Tone_E..Tone_Z, ids 4..25). The game's
// timeline lookup finds the last change before the song's time; for an arrangement with such tones the mod takes over
// what follows: it applies the tone itself and hands the game an id no switch case has, so the game does nothing more.
// Ids: 0..25 Tone_A..Tone_Z, SEVEN_TONE_BASE (26) the Base tone, SEVEN_TONE_NONE an id that names no tone.
// Slots (the profile's custom tone names, LAS_ToneCustomData_<extension>): 0 Base, 1..26 A..Z.
#ifndef RS_SEVEN_TONES_H
#define RS_SEVEN_TONES_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SEVEN_TONE_IDS 26          // Tone_A..Tone_Z
#define SEVEN_TONE_STOCK 4         // Tone_A..Tone_D: the game's own
#define SEVEN_TONE_EXTRA (SEVEN_TONE_IDS - SEVEN_TONE_STOCK)  // Tone_E..Tone_Z
#define SEVEN_TONE_BASE 26u
#define SEVEN_TONE_NONE 0xFFFFFFFFu
#define SEVEN_TONE_SLOTS 27        // Base, A..Z

// The tone a lookup's answer selects: no change before the time is the Base tone; an id past Z names none
static inline uint32_t seven_tone_select(int event, uint32_t raw) {
  return !event ? SEVEN_TONE_BASE : raw < SEVEN_TONE_IDS ? raw : SEVEN_TONE_NONE;
}

// The slot of an id (0 Base, 1..26 A..Z); SEVEN_TONE_NONE for none
static inline uint32_t seven_tone_slot(uint32_t id) {
  return id == SEVEN_TONE_BASE ? 0 : id < SEVEN_TONE_IDS ? id + 1 : SEVEN_TONE_NONE;
}

// A slot's manifest field ("Tone_Base", "Tone_A".."Tone_Z") and profile extension ("ToneBase", "ToneA".."ToneZ");
// 0 for a slot past Z
static inline int seven_tone_field(char *out, size_t n, uint32_t slot) {
  if (slot >= SEVEN_TONE_SLOTS) return 0;
  return slot ? snprintf(out, n, "Tone_%c", 'A' + (int)slot - 1) > 0 : snprintf(out, n, "Tone_Base") > 0;
}
static inline int seven_tone_extension(char *out, size_t n, uint32_t slot) {
  if (slot >= SEVEN_TONE_SLOTS) return 0;
  return slot ? snprintf(out, n, "Tone%c", 'A' + (int)slot - 1) > 0 : snprintf(out, n, "ToneBase") > 0;
}

// Whether the arrangement names the tone `id`: Base and A..D always (the game's own), E..Z when bit (id - 4) of
// `extra` is set
static inline int seven_tone_declared(uint32_t id, uint32_t extra) {
  return id < SEVEN_TONE_STOCK || id == SEVEN_TONE_BASE || (id < SEVEN_TONE_IDS && (extra >> (id - SEVEN_TONE_STOCK) & 1));
}

// The extra tones' letters ("E,F"), into out
static inline void seven_tone_letters(char *out, size_t n, uint32_t extra) {
  size_t k = 0;
  if (n) out[0] = 0;
  for (int i = 0; i < SEVEN_TONE_EXTRA && k + 3 <= n; i++)
    if (extra >> i & 1) {
      if (k) out[k++] = ',';
      out[k++] = (char)('E' + i);
      out[k] = 0;
    }
}

// The song's tone changes (`count` of {float time; u32 id}, as the game keeps them): the last one strictly before
// `time` (the lookup's rule). 1 and its id in *raw, or 0 when there is none (the Base tone).
static inline int seven_tone_at(const void *changes, size_t count, float time, uint32_t *raw) {
  const uint8_t *c = (const uint8_t *)changes;
  for (size_t i = count; i-- > 0;) {
    float t;
    memcpy(&t, c + 8 * i, 4);
    if (t < time) {
      memcpy(raw, c + 8 * i + 4, 4);
      return 1;
    }
  }
  return 0;
}

// A pointer of the game's width (4 or 8 bytes) at p
static inline uint64_t seven_tone_ptr(const uint8_t *p, int psize) {
  if (psize == 8) {
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
  }
  uint32_t v;
  memcpy(&v, p, 4);
  return v;
}

// A game string (efd string) at guest address `at`, its bytes s: the pointer at `size_off` is the text's end; the text
// is inline at the string's start while the pointer at `inline_off` is the address of that end pointer, else the
// pointer at its start points to it (Learn & Play: 0x10 and 0x14, 0x18 bytes; the Mac: 0x10 and 0x18, 0x20 bytes).
// 1 and the text's guest address and length, 0 for a broken one.
static inline int seven_tone_string(const uint8_t *s, uint64_t at, int psize, int64_t size_off, int64_t inline_off,
                                    uint64_t *text, uint64_t *len) {
  const uint64_t end = seven_tone_ptr(s + size_off, psize);
  const uint64_t data = seven_tone_ptr(s + inline_off, psize) == at + (uint64_t)size_off ? at : seven_tone_ptr(s, psize);
  if (!data || end < data || end - data > 0x10000) return 0;
  *text = data;
  *len = end - data;
  return 1;
}

// A player's choice so far, for one tone session (rs-extended-range's Player and the rejection it logs)
typedef struct {
  uint64_t session;            // the session the tone was applied for (a guest address)
  uint32_t selected;           // the tone applied last (SEVEN_TONE_NONE: none yet)
  int rejection;               // the last try failed: try again at the next lookup
  uint32_t rejected;           // what failed, for one log line a failure
  uint64_t rejected_object;
  uint64_t custom;             // the player's custom tone applied in its place (an object, 0 none)
} seven_tone_choice;

static inline void seven_tone_choice_reset(seven_tone_choice *c) {
  memset(c, 0, sizeof *c);
  c->selected = c->rejected = SEVEN_TONE_NONE;
}

// Whether the tone must be applied: not forced, nothing failed, the custom tone the same, and the tone the one applied
// for this session leaves it as it is
static inline int seven_tone_needs(const seven_tone_choice *c, uint64_t session, uint32_t id, int force, uint64_t custom) {
  return force || c->rejection || custom != c->custom || c->session != session || c->selected != id;
}

// Whether the outcome is news (a log line): a change of tone, of custom tone, or a recovery
static inline int seven_tone_changed(const seven_tone_choice *c, uint64_t session, uint32_t id, uint64_t custom) {
  return c->rejection || custom != c->custom || c->session != session || c->selected != id;
}

static inline void seven_tone_applied(seven_tone_choice *c, uint64_t session, uint32_t id, uint64_t custom) {
  c->session = session;
  c->selected = id;
  c->custom = custom;
  c->rejection = 0;
}

// A failure: 1 when it is a new one (log it), 0 when it repeats the last
static inline int seven_tone_failed(seven_tone_choice *c, uint32_t rejected, uint64_t object) {
  const int news = !c->rejection || c->rejected != rejected || c->rejected_object != object;
  c->rejection = 1;
  c->rejected = rejected;
  c->rejected_object = object;
  return news;
}

// The registration store (rs-extended-range's NativeRegistration): 62 records of three pointers (begin, end,
// capacity: 12 bytes in Learn & Play, 24 on the Mac), eight the game's own indexing skips, then 27 a player. The game's registration writes record 8 + 5 * player + slot of the store it is
// given, for slot < 5; given the store moved on by `seven_tone_store_shift` records and slot 0, it writes record
// `seven_tone_store_record`.
#define SEVEN_TONE_RECORDS 62
static inline uint32_t seven_tone_store_shift(uint32_t player, uint32_t slot) { return player * 22 + slot; }
static inline uint32_t seven_tone_store_record(uint32_t player, uint32_t slot) { return 8 + player * 27 + slot; }

#endif
