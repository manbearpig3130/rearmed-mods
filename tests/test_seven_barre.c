// The finger markers' barre logic of Seven-String Guitar (src/seven_barre.h): physical ranks, a finger's span, its
// anchor string, and the barre capsule's scale
#include <stdint.h>
#include <string.h>
#include "../src/seven_barre.h"
#include "check.h"

#define N 0xff

static unsigned span_of(const uint8_t *fingers, unsigned n, unsigned finger, int *ok) {
  unsigned lo, hi;
  seven_barre_span(fingers, n, finger, &lo, &hi, 0);
  *ok = hi != 0;
  return hi - lo + 1;  // as the game computes it: the unsigned wrap is the -5 / -6 of no match
}

static unsigned bass_span(const uint8_t *fingers, unsigned finger, int *ok) {
  unsigned lo, hi;
  seven_barre_span(fingers, 6, finger, &lo, &hi, 1);
  *ok = hi != 0;
  return hi - lo + 1;
}

// An extended bass (rs7string's FingerRank with bass): six slots in the order low B (4), E A D G (0-3), high C (5)
static void test_bass(void) {
  const unsigned order[6] = {4, 0, 1, 2, 3, 5};
  for (unsigned r = 0; r < 6; r++) CHECK(seven_barre_rank_of(order[r], 6, 1) == r);
  for (unsigned s = 0; s < 6; s++) CHECK(seven_barre_rank_of(s, 6, 0) == s);  // a guitar of six: slots as they are
  CHECK(seven_barre_rank_of(6, 7, 0) == 0);                                    // and a guitar of seven as before
  int ok;
  // a barre over the low B and the E: two strings, anchored on the low B (the loop reaches the E first)
  const uint8_t be[8] = {1, N, N, N, 1, N, N, N};
  CHECK(bass_span(be, 1, &ok) == 2 && ok);
  CHECK(seven_barre_anchor(be, 6, 0, 1) == 4 && seven_barre_anchor(be, 6, 4, 1) == 4);
  // slot order would have spanned E..low B as five strings
  unsigned lo, hi;
  seven_barre_span(be, 6, 1, &lo, &hi, 0);
  CHECK(hi - lo + 1 == 5);
  // low B to G (all five of a 5-string bass): five; with the high C: six; the high C alone: one, found
  const uint8_t five[8] = {2, 2, 2, 2, 2, N, N, N}, six[8] = {3, 3, 3, 3, 3, 3, N, N}, c[8] = {N, N, N, N, N, 4, N, N};
  CHECK(bass_span(five, 2, &ok) == 5 && ok);
  CHECK(bass_span(six, 3, &ok) == 6 && ok);
  CHECK(bass_span(c, 4, &ok) == 1 && ok && seven_barre_anchor(c, 6, 5, 1) == 5);
  // the G and the high C: two, anchored on the G
  const uint8_t gc[8] = {N, N, N, 1, N, 1, N, N};
  CHECK(bass_span(gc, 1, &ok) == 2 && seven_barre_anchor(gc, 6, 5, 1) == 3);
  // no such finger: the game's -5
  CHECK((int)bass_span(gc, 3, &ok) == -5 && !ok);
  // the clip's seek at the bass's gap (2.68 over the clip's 1.608): two strings reach 2.68 / 8.04 of the clip, not
  // 1 / 5 (x 5 / 3); from four strings the clip's end (scale 1 / seek), then the capsule grows
  CHECK(seven_barre_clip_scale(2, 2.68f, 1.608f) > 1.6666f && seven_barre_clip_scale(2, 2.68f, 1.608f) < 1.6668f);
  CHECK(seven_barre_clip_scale(3, 2.68f, 1.608f) > 1.6666f && seven_barre_clip_scale(3, 2.68f, 1.608f) < 1.6668f);
  CHECK(seven_barre_clip_scale(4, 2.68f, 1.608f) > 1.6666f && seven_barre_clip_scale(4, 2.68f, 1.608f) < 1.6668f);
  CHECK(seven_barre_clip_scale(5, 2.68f, 1.608f) > 1.2499f && seven_barre_clip_scale(5, 2.68f, 1.608f) < 1.2501f);
  CHECK(seven_barre_clip_scale(6, 2.68f, 1.608f) == 1.0f);  // the clip's end either way
  CHECK(seven_barre_clip_scale(1, 2.68f, 1.608f) == 1.0f && seven_barre_clip_scale(3, 0.0f, 1.608f) == 1.0f);
  CHECK(seven_barre_clip_scale(4, 1.608f, 1.608f) == 1.0f);  // the stock gap: the game's seek
  // the capsule: six strings of a bass are five gaps of 2.68 over the clip's 8.04
  CHECK(seven_barre_entity_scale(6, 2.68f, 1.608f) > 1.6666f && seven_barre_entity_scale(6, 2.68f, 1.608f) < 1.6668f);
  CHECK(seven_barre_entity_scale(3, 2.68f, 1.608f) == 1.0f);
}

int main(void) {
  test_bass();
  // ranks: six slots as slots; seven: string 6 is the lowest, 0-5 above it; eight: 7 lowest, then 6, then 0-5
  for (unsigned s = 0; s < 6; s++) CHECK(seven_barre_rank(s, 6) == s);
  CHECK(seven_barre_rank(6, 7) == 0 && seven_barre_rank(0, 7) == 1 && seven_barre_rank(5, 7) == 6);
  CHECK(seven_barre_rank(7, 8) == 0 && seven_barre_rank(6, 8) == 1 && seven_barre_rank(0, 8) == 2);

  int ok;
  // a barre of finger 1 over strings 6, 0, 1 (the low B, E, A): three strings, not 6-0+1
  const uint8_t barre[8] = {1, 1, N, N, N, N, 1, N};
  CHECK(span_of(barre, 7, 1, &ok) == 3 && ok);
  // the low B alone: span 1, found (rank 0 is its lowest: hi == 0 is the game's "no finger" test, so it reads as
  // not found; the span is still 1 as the game's own loop gives a finger on string 0 of six)
  const uint8_t low[8] = {N, N, N, N, N, N, 2, N};
  CHECK(span_of(low, 7, 2, &ok) == 1 && !ok);
  // strings 0 and 5 of a seven-slot template: ranks 1 and 6
  const uint8_t wide[8] = {3, N, N, N, N, 3, N, N};
  CHECK(span_of(wide, 7, 3, &ok) == 6 && ok);
  // no such finger: lo = 7, hi = 0: -6; six slots: -5
  CHECK((int)span_of(wide, 7, 4, &ok) == -6 && !ok);
  CHECK((int)span_of(wide, 6, 4, &ok) == -5 && !ok);
  // six slots equal the game's: strings 1..3 -> 3
  const uint8_t six[8] = {N, 1, 1, 1, N, N, N, N};
  CHECK(span_of(six, 6, 1, &ok) == 3 && ok);

  // the anchor: the finger's lowest string, whichever the loop reached first
  CHECK(seven_barre_anchor(barre, 7, 0, 0) == 6);  // loop reaches string 0 first, the barre starts at the low B
  CHECK(seven_barre_anchor(barre, 7, 1, 0) == 6);
  CHECK(seven_barre_anchor(barre, 7, 6, 0) == 6);
  CHECK(seven_barre_anchor(barre, 7, 2, 0) == 2);  // no finger there: unchanged
  CHECK(seven_barre_anchor(wide, 7, 0, 0) == 0);   // strings 0 and 5: the lower is 0
  CHECK(seven_barre_anchor(wide, 7, 5, 0) == 0);
  CHECK(seven_barre_anchor(six, 6, 2, 0) == 1);    // six slots: the lowest slot, as the game's
  CHECK(seven_barre_anchor(barre, 7, 9, 0) == 9);  // past the slots: unchanged
  const uint8_t eight[8] = {1, N, N, N, N, N, 1, 1};  // strings 0, 6, 7: the lowest is 7
  CHECK(seven_barre_anchor(eight, 8, 0, 0) == 7);

  // the capsule's scale: up to five gaps the stock capsule; a barre of seven is 6 / 5
  CHECK(seven_barre_entity_scale(1, 1.608f, 1.608f) == 1.0f);
  CHECK(seven_barre_entity_scale(6, 1.608f, 1.608f) == 1.0f);
  CHECK(seven_barre_entity_scale(7, 1.608f, 1.608f) > 1.1999f && seven_barre_entity_scale(7, 1.608f, 1.608f) < 1.2001f);
  CHECK(seven_barre_entity_scale(8, 1.608f, 1.608f) > 1.3999f && seven_barre_entity_scale(8, 1.608f, 1.608f) < 1.4001f);
  CHECK(seven_barre_entity_scale(7, 0.0f, 1.608f) == 1.0f && seven_barre_entity_scale(0, 1.608f, 1.608f) == 1.0f);
  // a spaced guitar (spacing_guitar7 = 2 x the stock gap): six of its gaps over the clip's five stock ones
  CHECK(seven_barre_entity_scale(7, 2 * 1.608f, 1.608f) > 2.3999f && seven_barre_entity_scale(7, 2 * 1.608f, 1.608f) < 2.4001f);
  CHECK(seven_barre_entity_scale(7, 0.5f * 1.608f, 1.608f) == 1.0f);  // narrower: never below the stock capsule
  return check_done("seven_barre");
}
