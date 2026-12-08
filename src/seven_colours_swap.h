// Seven-String Guitar (seven.h): the colours part's low B swap, as pure logic over the colour manager's eight-column
// tables (tests/test_seven_colours.c): rs7string's SwapBassLowB / RestoreBassSlots (src/features/colours/native.cpp,
// github.com/SomeeName/rs-extended-range, MIT, by SomeeName, as of 1.0.0-beta.7).
//
// An extended bass (five or six strings, no guitar in the song) has its low B as native string 4, where a guitar has
// its B string. The swap makes column 4 of every kind show column 6's colours (the pointers of all kinds, the V of the
// ramp kinds), the colours of string 6 that the unit gives its seventh string. With `high_c` ([Seven String]
// bass_high_c_b, on by default) column 5, a six-string bass's high C (a guitar's high e), shows the stock column 4: the
// colours of a guitar's B string, whatever RSMods made them. It is undone when the song has no such bass, and a build of
// the game's tables in between (which writes columns 0 to 5 afresh) is respected: only an entry still holding what the
// swap wrote is put back.
#ifndef RS_SEVEN_COLOURS_SWAP_H
#define RS_SEVEN_COLOURS_SWAP_H

#include <stddef.h>
#include <stdint.h>

enum {
  SEVEN_SWAP_MODES = 2,
  SEVEN_SWAP_KINDS = 28,
  SEVEN_SWAP_COLUMNS = 8,
  SEVEN_SWAP_LOW_B = 4,
  SEVEN_SWAP_HIGH_C = 5,
  SEVEN_SWAP_SOURCE = 6
};

// The tables of one manager: the colour pointers (ptr_size bytes each, 4 for Learn & Play, 8 on the Mac) and the V
// (four bytes each), [mode][kind][column]
typedef struct {
  uint8_t *ptrs, *uvs;
  int ptr_size;
} seven_swap_tables;

typedef struct {
  int swapped;                // the tables of `owner` show the swap
  const void *owner;          // whose (a new manager has stock columns 4 and 5 of its own)
  // [0] column 4 (the low B), [1] column 5 (the high C): what the swap replaced and what it wrote
  uint64_t saved_ptr[2][SEVEN_SWAP_MODES][SEVEN_SWAP_KINDS], swapped_ptr[2][SEVEN_SWAP_MODES][SEVEN_SWAP_KINDS];
  uint32_t saved_uv[2][SEVEN_SWAP_MODES][SEVEN_SWAP_KINDS], swapped_uv[2][SEVEN_SWAP_MODES][SEVEN_SWAP_KINDS];
} seven_swap;

// Whether it is wanted: seven_bass_low_b (seven_model.h), a song's extended bass without a guitar or the tuner's target

// ---- per player (co-op): rs7string's BassSlot and its hooks CBUV / CBRGB / CBSTR (colours/hooks_bass.cpp, #170, #330)
// The swap above is song-wide, so it waits for a song without a guitar: in co-op a guitar's B string would turn grey.
// Per player, the game's colour getters are given another string instead: for a player whose instrument is built as an
// extended bass (`shift`), the low B (string 4) asks for column 6, and with `high_c` the high C (string 5) for column
// 4, a guitar's B string, unless the song-wide swap already shows that in column 5 (`song_swap`). Other strings, and
// every string of a guitar or a four-string bass, keep their own column. The same kinds as rs7string's three getters:
// 1 and 2 (the string lines), 15, 16 and 17 (the notes, sustains, neck targets and chord notes); the Mac reads every
// kind through one getter and is held to these (seven_bass_slot_kind).
static inline int seven_bass_slot(int string, int shift, int song_swap, int high_c) {
  if (!shift) return string;
  if (string == SEVEN_SWAP_LOW_B) return SEVEN_SWAP_SOURCE;
  if (string == SEVEN_SWAP_HIGH_C && high_c && !song_swap) return SEVEN_SWAP_LOW_B;
  return string;
}
static inline int seven_bass_slot_kind(int kind) { return kind == 1 || kind == 2 || (kind >= 15 && kind <= 17); }

// Column 4 shows column 6 in every kind (the V only in uv_kinds), and with `high_c` column 5 shows the stock column 4.
// `owner` is the manager. Applying twice does nothing.
void seven_swap_apply(seven_swap *s, const seven_swap_tables *t, const void *owner, const int *uv_kinds, int n_uv,
                      int high_c);
// Puts back what the swap wrote, entry by entry, where the entry still holds it; a different owner's tables are left
// as they are (the swap is forgotten). Does nothing when there is no swap.
void seven_swap_restore(seven_swap *s, const seven_swap_tables *t, const void *owner);

#endif
