// A manifest's tone slots as Tone Host sends a tone (src/song_plan.c): each slot's tone by its key, every knob of its
// gear, its volume as the balance, its gear in the signal's order whatever order the manifest has it in, numbers as the
// game's floats print, an empty slot, and text that is no manifest.
#include <string.h>

#include "../src/song_plan.h"
#include "check.h"

int main(void) {
  static const char manifest[] =
      "{\"Entries\": {\"0A\": {\"Attributes\": {\"ArrangementName\": \"Lead\", \"MaxPhraseDifficulty\": 22,\n"
      " \"Phrases\": [{\"MaxDifficulty\": 0, \"Name\": \"default\"}], \"Tone_A\": \"song_clean\", \"Tone_B\": \"Song_Dist\",\n"
      " \"Tone_Base\": \"song_clean\", \"Tone_C\": \"\", \"Tone_D\": \"\", \"Tone_Multiplayer\": \"\",\n"
      " \"Tones\": [\n"
      "  {\"GearList\": {\"Rack1\": {\"Type\": \"Racks\", \"KnobValues\": {\"Rack_Test_Freq\": 0.900005, \"Rack_Test_Q\": 0},\n"
      "     \"Key\": \"Rack_Test\"}, \"Amp\": {\"Type\": \"Amps\", \"KnobValues\": {\"Amp_Test_Gain\": 1, \"Amp_Test_Bass\": 22},\n"
      "     \"Key\": \"Amp_Test\"}, \"Cabinet\": {\"Type\": \"Cabinets\", \"KnobValues\": {}, \"Key\": \"Cab_Test\"}},\n"
      "   \"ToneDescriptors\": [\"$[1]CLEAN\"], \"NameSeparator\": \" - \", \"IsCustom\": true, \"Volume\": \"-24.750\",\n"
      "   \"Key\": \"song_clean\", \"Name\": \"A \\\"clean\\\" one\", \"SortOrder\": 22},\n"
      "  {\"GearList\": {\"PrePedal1\": {\"KnobValues\": {\"Pedal_Test_63\": -3, \"Other_Knob\": 5}, \"Key\": \"Pedal_Test\"},\n"
      "     \"Amp\": {\"KnobValues\": {\"Amp_Test_Gain\": 79}, \"Key\": \"Amp_Test\"}},\n"
      "   \"Volume\": -19.4793, \"Key\": \"song_dist\", \"Name\": \"dist\"}],\n"
      " \"Tuning\": {\"string0\": 0}}}}}";
  static song_plan p;
  CHECK(song_plan_parse(manifest, &p));
  CHECK(p.max_difficulty == 22);
  CHECK(!strcmp(p.gear[0], " Rack_Test_Freq=0.900005 Rack_Test_Q=0 Amp_Test_Gain=1 Amp_Test_Bass=22 Meter_Tone_Balance_Return=-24.75 @chain=Amp_Test,Cab_Test,Rack_Test"));
  CHECK(!strcmp(p.gear[1], p.gear[0]));
  // a slot's name in another case, a knob that is no gear's left out, a volume written as a number
  CHECK(!strcmp(p.gear[2], " Pedal_Test_63=-3 Amp_Test_Gain=79 Meter_Tone_Balance_Return=-19.4793 @chain=Pedal_Test,Amp_Test"));
  CHECK(!*p.gear[3] && !*p.gear[4]);
  CHECK(!song_plan_parse("{\"Entries\": {}}", &p) && p.max_difficulty == -1);
  CHECK(!song_plan_parse("{\"Tones\": [{\"Key\": \"a\", \"Volume\": \"1\"", &p));  // cut short
  CHECK(!song_plan_parse("{\"Tone_Base\": \"missing\", \"Tones\": [{\"Key\": \"other\", \"Volume\": \"1\"}]}", &p));
  // the changes: lines of at most the given length, every change kept, past Tone_D passed over, all or nothing
  {
    static float at[1024];
    static int slot[1024];
    for (int i = 0; i < 1024; i++) at[i] = 1.5f * (float)i, slot[i] = i % 7 == 6 ? 9 : i % 5;
    static char out[32768];
    size_t len = (size_t)snprintf(out, sizeof out, "plan x\n");
    CHECK(song_plan_changes(out, sizeof out, &len, at, slot, 1024, 400));
    CHECK(len == strlen(out));
    int items = 0, lines = 0, longest = 0, ended = 0;
    for (char *l = out, *e; *l; l = e + 1) {
      e = strchr(l, '\n');
      if (!e) break;
      if ((int)(e - l + 1) > longest) longest = (int)(e - l + 1);
      if (!strncmp(l, "planat", 6)) {
        lines++;
        for (char *c = l + 6; c < e; c++) items += *c == ':';
      }
      ended = !strncmp(l, "planend\n", 8);
    }
    int want = 0;
    for (int i = 0; i < 1024; i++) want += slot[i] < SONG_PLAN_SLOTS;
    CHECK(items == want);
    CHECK(lines > 1);
    CHECK(longest <= 400);
    CHECK(ended);
    CHECK(strstr(out, "planat 0.000:0 1.500:1 3.000:2"));
    // too small a buffer: 0, and the text before as it was
    char small[600] = "plan y\n";
    len = strlen(small);
    CHECK(!song_plan_changes(small, sizeof small, &len, at, slot, 1024, 400));
    CHECK(len == 7 && !strcmp(small, "plan y\n"));
    // none: an empty planat line and the end
    len = 0;
    CHECK(song_plan_changes(small, sizeof small, &len, at, slot, 0, 400) && !strcmp(small, "planat\nplanend\n"));
  }
  return check_done("test_song_plan");
}
