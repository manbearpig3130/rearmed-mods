// The names of 7/8-string tunings (src/seven_tuning_names.h), with rs7string beta.4's deeper drops
#include <string.h>
#include "../src/seven_tuning_names.h"
#include "../src/seven_tuning_sort.h"
#include "check.h"

static int is(const char *got, const char *want) { return got && !strcmp(got, want); }

// 7 strings: all six at k, the low B at low
static const char *n7(int k, int low) {
  const int t[7] = {k, k, k, k, k, k, low};
  return name7(t);
}

static const char *n8(int k, int low) {
  const int t[8] = {k, k, k, k, k, k, k, low};
  return name8(t);
}

// The song list's sort by tuning (seven_tuning_sort.h, after rs7string's tests/tuner/test_tuningsort.cpp)
static void test_sort(void) {
  char key[64];
  // a stock chart keeps its sum and key; an unknown kind is stock
  CHECK(seven_sort_pack(SEVEN_SORT_STOCK, -4, -2) == 0 && seven_sort_sum(0, -12) == -12);
  CHECK(seven_sort_key(key, sizeof key, 0, "-2-2-2-2-2-2") && is(key, "-2-2-2-2-2-2"));
  CHECK(seven_sort_pack(9, 1, 1) == 0 && seven_sort_kind(0x09) == SEVEN_SORT_STOCK && seven_sort_sum(0x09, 5) == 5);
  // a Drop G 7-string: string0..5 at -2 (sum -12), the 7th at -4
  uint32_t p = seven_sort_pack(SEVEN_SORT_SEVEN, -4, 99);
  CHECK(seven_sort_kind(p) == SEVEN_SORT_SEVEN && seven_sort_extra(p, 0) == -4 && seven_sort_extra(p, 1) == 0);
  CHECK(seven_sort_sum(p, -12) == 1000 - 16);
  CHECK(seven_sort_key(key, sizeof key, p, "-2-2-2-2-2-2") && is(key, "-2-2-2-2-2-2|-4"));
  // an 8-string adds both extra strings
  p = seven_sort_pack(SEVEN_SORT_EIGHT, -1, 3);
  CHECK(seven_sort_sum(p, 0) == 2000 + 2);
  CHECK(seven_sort_key(key, sizeof key, p, "000000") && is(key, "000000|-1|3"));
  // a bass only its base
  const uint32_t five = seven_sort_pack(SEVEN_SORT_BASS5, -5, -7), six = seven_sort_pack(SEVEN_SORT_BASS6, -5, -7);
  CHECK(seven_sort_sum(five, -2) == 3000 - 2 && seven_sort_sum(six, -2) == 4000 - 2);
  CHECK(seven_sort_key(key, sizeof key, five, "-200000") && is(key, "-200000"));
  // the extras clamped
  p = seven_sort_pack(SEVEN_SORT_EIGHT, -500, 500);
  CHECK(seven_sort_extra(p, 0) == -100 && seven_sort_extra(p, 1) == 100);
  // the kinds never share a sum range (two octaves on every string)
  for (unsigned kind = SEVEN_SORT_SEVEN; kind <= SEVEN_SORT_BASS6; kind++) {
    const uint32_t low = seven_sort_pack(kind, -24, -24), high = seven_sort_pack(kind, 24, 24);
    CHECK(seven_sort_sum(low, -24 * 6) >= (int)kind * SEVEN_SORT_BASE - 24 * 8);
    CHECK(seven_sort_sum(high, 24 * 6) <= (int)kind * SEVEN_SORT_BASE + 24 * 8);
  }
  // from read_extended's count
  const int t[8] = {-2, -2, -2, -2, -2, -2, -4, -5};
  CHECK(seven_sort_kind(seven_sort_of(7, t)) == SEVEN_SORT_SEVEN && seven_sort_extra(seven_sort_of(7, t), 0) == -4);
  CHECK(seven_sort_extra(seven_sort_of(8, t), 1) == -5 && seven_sort_kind(seven_sort_of(6, t)) == SEVEN_SORT_BASS6);
  CHECK(seven_sort_of(6 - 6, t) == 0 && seven_sort_of(4, t) == 0);
  // a key that doesn't fit: 0, the stock key kept
  char small[8];
  CHECK(!seven_sort_key(small, sizeof small, seven_sort_pack(SEVEN_SORT_SEVEN, -4, 0), "-2-2-2-") && is(small, "-2-2-2-"));
}

int main(void) {
  test_sort();
  seven_names_build();
  // the families as before
  CHECK(is(n7(0, 0), "B Standard"));
  CHECK(is(n7(0, -2), "Drop A"));
  CHECK(is(n7(-1, -3), "Bb Drop Ab"));
  CHECK(is(n7(-7, -7), "E Standard"));
  CHECK(is(n7(-9, -11), "D Drop C"));
  CHECK(is(n7(1, 1), "C Standard"));
  CHECK(n7(0, -1) == NULL);  // one below: no name
  CHECK(n7(0, 1) == NULL);
  CHECK(n7(2, 2) == NULL);   // outside the families
  CHECK(n7(-10, -10) == NULL);
  // a deeper drop: the lowest string 3..5 below its family
  CHECK(is(n7(0, -3), "Drop Ab"));
  CHECK(is(n7(0, -4), "Drop G"));
  CHECK(is(n7(0, -5), "Drop F#"));
  CHECK(n7(0, -6) == NULL);
  CHECK(is(n7(-2, -6), "A Drop F"));    // A Standard, the low B at F
  CHECK(is(n7(-2, -7), "A Drop E"));     // five below
  CHECK(is(n7(-1, -4), "Bb Drop G"));
  CHECK(is(n7(1, -2), "C Drop A"));
  CHECK(is(n7(-3, -8), "Ab Drop Eb"));   // the families' spelling: flats
  CHECK(is(n7(-5, -10), "Gb Drop Db"));
  CHECK(is(n7(-9, -14), "D Drop A"));
  CHECK(n7(-9, -15) == NULL);
  { const int t[7] = {0, 0, 0, 0, 0, 1, -4}; CHECK(name7(t) == NULL); }  // the other strings must agree
  // the alternates still win by their exact offsets
  { const int t[7] = {-2, 0, 0, 0, 0, 0, -2}; CHECK(is(name7(t), "Extended Drop D")); }
  { const int t[7] = {-4, -2, -2, -2, -2, -2, -4}; CHECK(is(name7(t), "Extended Drop C")); }
  // 8 strings (low F#): the families and the deeper drops
  CHECK(is(n8(0, 0), "F# Standard"));
  CHECK(is(n8(0, -2), "Drop E"));
  CHECK(is(n8(0, -3), "Drop Eb"));
  CHECK(is(n8(0, -5), "Drop Db"));
  CHECK(is(n8(-2, -5), "E Drop Db"));
  CHECK(n8(0, -6) == NULL);
  { const int t[8] = {0, 0, 0, 0, 0, 1, 0, 0}; CHECK(name8(t) == NULL); }
  // 5/6-string bass (rs7string's NameBass): the low B (string 4) names it, every other played string at one offset
  {
    const int beadg[6] = {0, 0, 0, 0, 0, 0}, down[6] = {-1, -1, -1, -1, -1, 0}, drop_a[6] = {0, 0, 0, 0, -2, 0};
    const int drop_g[6] = {0, 0, 0, 0, -4, 0}, a_drop_fs[6] = {-2, -2, -2, -2, -5, -2}, too_low[6] = {0, 0, 0, 0, -6, 0};
    const int up[6] = {0, 0, 0, 0, 1, 0}, third[6] = {0, 0, 1, 0, 0, 0};
    CHECK(is(name_bass(beadg, 5), "B Standard"));
    CHECK(is(name_bass(beadg, 6), "B Standard"));
    CHECK(is(name_bass(down, 5), "Bb Standard"));  // [5] is not played on 5 strings
    CHECK(name_bass(down, 6) == NULL);
    CHECK(is(name_bass(drop_a, 5), "Drop A"));  // the low B two below the others
    CHECK(is(name_bass(drop_a, 6), "Drop A"));
    CHECK(name_bass(beadg, 4) == NULL);
    CHECK(name_bass(beadg, 7) == NULL);
    CHECK(is(name_bass(drop_g, 5), "Drop G"));
    CHECK(is(name_bass(a_drop_fs, 6), "A Drop F#"));
    CHECK(name_bass(too_low, 5) == NULL);  // 6 below: no name
    CHECK(name_bass(up, 5) == NULL);       // the low B above the others
    CHECK(name_bass(third, 5) == NULL);    // another string off
  }
  // the mark's count
  {
    char out[32];
    suffix_n(out, sizeof out, "7Str", 8); CHECK(is(out, "8Str"));
    suffix_n(out, sizeof out, "7Str", 5); CHECK(is(out, "5Str"));
    suffix_n(out, sizeof out, "7Str", 6); CHECK(is(out, "6Str"));
    suffix_n(out, sizeof out, "7-String", 8); CHECK(is(out, "8-String"));
    suffix_n(out, sizeof out, "", 5); CHECK(is(out, "5Str"));
    suffix_n(out, sizeof out, "Ext", 6); CHECK(is(out, "6Str"));
    suffix_n(out, sizeof out, NULL, 8); CHECK(is(out, "8Str"));
  }
  return check_done("seven_names");
}
