// Seven-String Guitar (seven.h): the song list's sort and filter by tuning with extended charts, the pure part: values
// in, values out (tests/test_seven_names.c). A port of rs7string's tuningsort.cpp (github.com/SomeeName/rs-extended-range,
// MIT, by SomeeName: src/features/tuner/tuningsort.cpp, 1.0.0-beta.7, its issue #327); the game side is seven_names.c's
// TSUM and TFLT.
//
// The song list sorts and groups its rows by the sum of string0..5 and a key made of the six offsets printed back to
// back, which one function of the game writes into each row. An extended chart would land in the stock groups (a
// 7-string B Standard is all zero, as E Standard), so its sum is moved by a fixed base per kind: 1000 for a 7-string
// guitar, 2000 for an 8-string, 3000 for a 5-string bass, 4000 for a 6-string bass. Real offsets stay within a few
// octaves, so no extended sum reaches a stock sum or another kind's range. A guitar also adds its extra strings'
// offsets to the sum and appends them to the key ("|-4"), so its tunings sort apart; a bass's extra strings are already
// in string0..5.
#ifndef RS_SEVEN_TUNING_SORT_H
#define RS_SEVEN_TUNING_SORT_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { SEVEN_SORT_STOCK, SEVEN_SORT_SEVEN, SEVEN_SORT_EIGHT, SEVEN_SORT_BASS5, SEVEN_SORT_BASS6 };
#define SEVEN_SORT_BASE 1000  // the sum's distance between two kinds
#define SEVEN_SORT_EXTRA_LIMIT 100

// The extra strings' offsets a kind adds to the sum and the key
static inline int seven_sort_extras(unsigned kind) {
  return kind == SEVEN_SORT_SEVEN ? 1 : kind == SEVEN_SORT_EIGHT ? 2 : 0;
}

static inline uint32_t seven_sort_byte(int v) {
  v = v < -SEVEN_SORT_EXTRA_LIMIT ? -SEVEN_SORT_EXTRA_LIMIT : v > SEVEN_SORT_EXTRA_LIMIT ? SEVEN_SORT_EXTRA_LIMIT : v;
  return (uint32_t)(uint8_t)(int8_t)v;
}

// A classification in one value: the kind in bits 0-7, the 7th and 8th strings' offsets (clamped to -100..100) in
// bits 8-15 and 16-23 as signed bytes, kept only for the kinds that have them. 0: a stock chart.
static inline uint32_t seven_sort_pack(unsigned kind, int t6, int t7) {
  if (kind == SEVEN_SORT_STOCK || kind > SEVEN_SORT_BASS6) return 0;
  const int extras = seven_sort_extras(kind);
  return kind | (extras > 0 ? seven_sort_byte(t6) << 8 : 0) | (extras > 1 ? seven_sort_byte(t7) << 16 : 0);
}

// The kind of an extended instrument's string count (seven_names.c's read_extended: 7 / 8 a guitar, 5 / 6 a bass)
static inline uint32_t seven_sort_of(int count, const int t[8]) {
  switch (count) {
  case 7: return seven_sort_pack(SEVEN_SORT_SEVEN, t[6], 0);
  case 8: return seven_sort_pack(SEVEN_SORT_EIGHT, t[6], t[7]);
  case 5: return seven_sort_pack(SEVEN_SORT_BASS5, 0, 0);
  case 6: return seven_sort_pack(SEVEN_SORT_BASS6, 0, 0);
  default: return 0;
  }
}

static inline unsigned seven_sort_kind(uint32_t packed) {
  const unsigned kind = packed & 0xFF;
  return kind > SEVEN_SORT_BASS6 ? SEVEN_SORT_STOCK : kind;
}

// index 0: the 7th string, 1: the 8th
static inline int seven_sort_extra(uint32_t packed, int index) {
  return index < 0 || index > 1 ? 0 : (int)(int8_t)(uint8_t)(packed >> (8 + 8 * index));
}

// The row's sum for a chart whose six stock offsets add up to stock_sum; a stock chart keeps it
static inline int seven_sort_sum(uint32_t packed, int stock_sum) {
  const unsigned kind = seven_sort_kind(packed);
  int sum = stock_sum + SEVEN_SORT_BASE * (int)kind;
  for (int i = 0; i < seven_sort_extras(kind); i++) sum += seven_sort_extra(packed, i);
  return sum;
}

// The row's key for a chart whose six offsets printed back to back are stock_key, into out (n bytes); a stock chart
// keeps it. 0 when it doesn't fit (out then holds stock_key, cut).
static inline int seven_sort_key(char *out, size_t n, uint32_t packed, const char *stock_key) {
  const unsigned kind = seven_sort_kind(packed);
  int k = snprintf(out, n, "%s", stock_key);
  if (k < 0 || (size_t)k >= n) return 0;
  for (int i = 0; i < seven_sort_extras(kind); i++) {
    const int w = snprintf(out + k, n - (size_t)k, "|%d", seven_sort_extra(packed, i));
    if (w < 0 || (size_t)w >= n - (size_t)k) {
      out[k] = 0;
      return 0;
    }
    k += w;
  }
  return 1;
}

#endif
