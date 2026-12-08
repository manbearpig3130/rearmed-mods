// Extended tones of Seven-String Guitar (src/seven_tones.h): the tone a lookup selects, the slots' names, the change
// before a time, Learn & Play's strings, when a tone is applied again, and the registration store's records
#include <stdint.h>
#include <string.h>
#include "../src/seven_tones.h"
#include "check.h"

static void test_select(void) {
  CHECK(seven_tone_select(0, 7) == SEVEN_TONE_BASE);  // no change yet: Base, whatever the id says
  CHECK(seven_tone_select(1, 0) == 0);
  CHECK(seven_tone_select(1, 3) == 3);
  CHECK(seven_tone_select(1, 4) == 4);    // Tone_E
  CHECK(seven_tone_select(1, 25) == 25);  // Tone_Z
  CHECK(seven_tone_select(1, 26) == SEVEN_TONE_NONE);
  CHECK(seven_tone_select(1, SEVEN_TONE_NONE) == SEVEN_TONE_NONE);
}

static void test_slots(void) {
  CHECK(seven_tone_slot(SEVEN_TONE_BASE) == 0);
  CHECK(seven_tone_slot(0) == 1);
  CHECK(seven_tone_slot(4) == 5);
  CHECK(seven_tone_slot(25) == 26);
  CHECK(seven_tone_slot(SEVEN_TONE_NONE) == SEVEN_TONE_NONE);
  char s[32];
  CHECK(seven_tone_field(s, sizeof s, 0) && !strcmp(s, "Tone_Base"));
  CHECK(seven_tone_field(s, sizeof s, 1) && !strcmp(s, "Tone_A"));
  CHECK(seven_tone_field(s, sizeof s, 5) && !strcmp(s, "Tone_E"));
  CHECK(seven_tone_field(s, sizeof s, 26) && !strcmp(s, "Tone_Z"));
  CHECK(!seven_tone_field(s, sizeof s, 27));
  CHECK(seven_tone_extension(s, sizeof s, 0) && !strcmp(s, "ToneBase"));
  CHECK(seven_tone_extension(s, sizeof s, 6) && !strcmp(s, "ToneF"));
  CHECK(!seven_tone_extension(s, sizeof s, 27));
  // the slot of every id names the field the manifest has for it
  for (uint32_t id = 0; id < SEVEN_TONE_IDS; id++) {
    CHECK(seven_tone_field(s, sizeof s, seven_tone_slot(id)));
    CHECK(s[5] == 'A' + (int)id && !s[6]);
  }
}

static void test_declared(void) {
  const uint32_t ef = 1u << 0 | 1u << 1;  // Tone_E and Tone_F
  for (uint32_t id = 0; id < 4; id++) CHECK(seven_tone_declared(id, 0));
  CHECK(seven_tone_declared(SEVEN_TONE_BASE, 0));
  CHECK(seven_tone_declared(4, ef) && seven_tone_declared(5, ef));
  CHECK(!seven_tone_declared(6, ef));
  CHECK(!seven_tone_declared(4, 0));
  CHECK(seven_tone_declared(25, 1u << 21) && !seven_tone_declared(25, ef));
  CHECK(!seven_tone_declared(SEVEN_TONE_NONE, 0xffffffffu));
  char s[80];
  seven_tone_letters(s, sizeof s, ef);
  CHECK(!strcmp(s, "E,F"));
  seven_tone_letters(s, sizeof s, 1u << 21);
  CHECK(!strcmp(s, "Z"));
  seven_tone_letters(s, sizeof s, 0);
  CHECK(!s[0]);
  seven_tone_letters(s, sizeof s, (1u << SEVEN_TONE_EXTRA) - 1);
  CHECK(strlen(s) == 2 * SEVEN_TONE_EXTRA - 1 && s[0] == 'E' && s[strlen(s) - 1] == 'Z');
  seven_tone_letters(s, 3, ef);  // cut short, never past the buffer
  CHECK(!strcmp(s, "E"));
}

static void put(uint8_t *at, float t, uint32_t id) {
  memcpy(at, &t, 4);
  memcpy(at + 4, &id, 4);
}

static void test_at(void) {
  uint8_t c[8 * 3];
  put(c, 10.0f, 4);
  put(c + 8, 20.0f, 0);
  put(c + 16, 30.0f, 5);
  uint32_t raw = 99;
  CHECK(!seven_tone_at(c, 3, 5.0f, &raw) && raw == 99);  // before the first: none (Base)
  CHECK(!seven_tone_at(c, 3, 10.0f, &raw));              // strictly before: a change at the time is not yet
  CHECK(seven_tone_at(c, 3, 10.5f, &raw) && raw == 4);
  CHECK(seven_tone_at(c, 3, 20.5f, &raw) && raw == 0);
  CHECK(seven_tone_at(c, 3, 1e6f, &raw) && raw == 5);
  CHECK(!seven_tone_at(c, 0, 1e6f, &raw));
}

static void words32(uint8_t *b, const uint32_t w[6]) { memcpy(b, w, 24); }
static void words64(uint8_t *b, const uint64_t w[4]) { memcpy(b, w, 32); }

static void test_string(void) {
  uint64_t text, len;
  uint8_t b[32];
  // Learn & Play (0x18 bytes, end +0x10, inline mark +0x14): inline while +0x14 is at+0x10
  const uint64_t at = 0x1000;
  words32(b, (const uint32_t[6]){0x656e6f54, 0x45, 0, 0, at + 5, at + 0x10});
  CHECK(seven_tone_string(b, at, 4, 0x10, 0x14, &text, &len) && text == at && len == 5);
  words32(b, (const uint32_t[6]){0x9000, 0, 0, 0, 0x9000 + 40, 0x9000 + 64});  // on the heap: +0 points at it
  CHECK(seven_tone_string(b, at, 4, 0x10, 0x14, &text, &len) && text == 0x9000 && len == 40);
  words32(b, (const uint32_t[6]){0, 0, 0, 0, at, at + 0x10});
  CHECK(seven_tone_string(b, at, 4, 0x10, 0x14, &text, &len) && len == 0);
  words32(b, (const uint32_t[6]){0x9000, 0, 0, 0, 0x8000, 0});  // its end before its text
  CHECK(!seven_tone_string(b, at, 4, 0x10, 0x14, &text, &len));
  words32(b, (const uint32_t[6]){0, 0, 0, 0, 0, 0});
  CHECK(!seven_tone_string(b, at, 4, 0x10, 0x14, &text, &len));
  words32(b, (const uint32_t[6]){0x9000, 0, 0, 0, 0x9000 + 0x20000, 0});
  CHECK(!seven_tone_string(b, at, 4, 0x10, 0x14, &text, &len));
  // the Mac (0x20 bytes, end +0x10, inline mark +0x18), addresses past 4 GB
  const uint64_t mat = 0x7f0000001000ull;
  words64(b, (const uint64_t[4]){0x45656e6f54ull, 0, mat + 6, mat + 0x10});
  CHECK(seven_tone_string(b, mat, 8, 0x10, 0x18, &text, &len) && text == mat && len == 6);
  words64(b, (const uint64_t[4]){0x7f0000009000ull, 0, 0x7f0000009000ull + 40, 0x7f0000009000ull + 64});
  CHECK(seven_tone_string(b, mat, 8, 0x10, 0x18, &text, &len) && text == 0x7f0000009000ull && len == 40);
  words64(b, (const uint64_t[4]){0, 0, 0, 0});
  CHECK(!seven_tone_string(b, mat, 8, 0x10, 0x18, &text, &len));
  // a 32-bit read never takes the upper half of a wider word
  CHECK(seven_tone_ptr((const uint8_t *)(const uint64_t[1]){0x1122334455667788ull}, 4) == 0x55667788u);
  CHECK(seven_tone_ptr((const uint8_t *)(const uint64_t[1]){0x1122334455667788ull}, 8) == 0x1122334455667788ull);
}

static void test_choice(void) {
  seven_tone_choice c;
  seven_tone_choice_reset(&c);
  const uint64_t s = 0x7f0000004000ull, other = 0x7f0000005000ull;  // the Mac's addresses: wider than 32 bits
  CHECK(seven_tone_needs(&c, s, SEVEN_TONE_BASE, 0, 0));  // nothing applied yet
  seven_tone_applied(&c, s, SEVEN_TONE_BASE, 0);
  CHECK(!seven_tone_needs(&c, s, SEVEN_TONE_BASE, 0, 0));  // the same tone: the lookup leaves it
  CHECK(seven_tone_needs(&c, s, SEVEN_TONE_BASE, 1, 0));   // forced (a seek, a refresh): again
  CHECK(!seven_tone_changed(&c, s, SEVEN_TONE_BASE, 0));   // but no news
  CHECK(seven_tone_needs(&c, s, 4, 0, 0) && seven_tone_changed(&c, s, 4, 0));  // Tone_E
  CHECK(seven_tone_needs(&c, other, SEVEN_TONE_BASE, 0, 0));                  // a new session
  CHECK(seven_tone_needs(&c, s, SEVEN_TONE_BASE, 0, 0x7000));                 // a custom tone now
  seven_tone_applied(&c, s, 4, 0x7000);
  CHECK(!seven_tone_needs(&c, s, 4, 0, 0x7000));
  CHECK(seven_tone_needs(&c, s, 4, 0, 0));  // the custom tone gone: the chart's again
  // failures: a log line for each new one, the tone tried at every lookup until it takes
  CHECK(seven_tone_failed(&c, 6, 0));
  CHECK(!seven_tone_failed(&c, 6, 0));
  CHECK(seven_tone_needs(&c, s, 4, 0, 0x7000));  // after a failure, again even for the same tone
  CHECK(seven_tone_failed(&c, 7, 0));
  CHECK(seven_tone_failed(&c, 7, 0x8000));
  CHECK(seven_tone_changed(&c, s, 4, 0x7000));  // a recovery is news
  seven_tone_applied(&c, s, 4, 0x7000);
  CHECK(!c.rejection && !seven_tone_needs(&c, s, 4, 0, 0x7000));
  CHECK(seven_tone_needs(&c, s & 0xffffffffu, 4, 0, 0x7000));  // a session equal in its low half only is another
  CHECK(seven_tone_failed(&c, 7, 0x8000));  // a failure after a success is new again
}

static void test_store(void) {
  // the game writes record 8 + 5 * player + slot (slot < 5) of the store it is given; moved on, slot 0 lands on the
  // mod's record, every one inside the store and none shared
  uint8_t seen[SEVEN_TONE_RECORDS] = {0};
  for (uint32_t player = 0; player < 2; player++)
    for (uint32_t slot = 5; slot < SEVEN_TONE_SLOTS; slot++) {
      const uint32_t r = seven_tone_store_record(player, slot);
      CHECK(seven_tone_store_shift(player, slot) + 8 + 5 * player == r);
      CHECK(r < SEVEN_TONE_RECORDS);
      CHECK(r >= 8 && !seen[r]);
      if (r < SEVEN_TONE_RECORDS) seen[r] = 1;
    }
}

int main(void) {
  test_select();
  test_slots();
  test_declared();
  test_at();
  test_string();
  test_choice();
  test_store();
  return check_done("test_seven_tones");
}
