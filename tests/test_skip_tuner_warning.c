// Skip Tuner Warning (src/mod_skip_tuner_warning.c): the profile option set and taken out in its JSON
// (src/rsmods_profiles.c), and the first frame on a save folder made here
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/mod_skip_tuner_warning.c"
#include "check.h"

// What the game would give: the key at the address of its name (rc_slide 0, so the address is the host's)
static uint8_t g_test_key[32];
static int g_on = 1;
uint64_t rc_slide;
uint64_t rc_addr(const char *name) { return strcmp(name, "key_profile") ? 0 : (uint64_t)(uintptr_t)g_test_key; }
const char *rc_target(void) { return "test"; }
void rsm_log(const char *fmt, ...) { (void)fmt; }
int rsm_on(const char *key) { return !strcmp(key, "SkipTunerWarning") && g_on; }

static uint8_t *read_all(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  static uint8_t buf[1 << 16];
  *n = fread(buf, 1, sizeof buf, f);
  fclose(f);
  return buf;
}

static void write_file(const char *path, const void *data, size_t n) {
  FILE *f = fopen(path, "wb");
  fwrite(data, 1, n, f);
  fclose(f);
}

static const uint8_t HEADER[16] = {'E', 'V', 'A', 'S', 1, 0, 0, 0, 0x6b, 0x9e, 0x13, 0x02, 0, 0, 0x10, 0x01};

static void write_profile_file(const char *path, const char *json) {
  size_t n;
  uint8_t *f = rsm_profiles_encode(json, HEADER, g_test_key, &n);
  write_file(path, f, n);
  free(f);
}

static char *read_profile_json(const char *path) {
  size_t n;
  uint8_t *d = read_all(path, &n);
  return d ? rsm_profiles_decode(d, n, g_test_key) : NULL;
}

// The option as the edit finds it: 1 true, 0 another value, -1 none, -2 no Options
static int option(const char *json) {
  int was;
  free(rsm_profile_option_edit(json, OPTION, 1, &was));
  return was;
}

int main(void) {
  for (int i = 0; i < 32; i++) g_test_key[i] = (uint8_t)(i * 5 + 1);
  int was;

  // As the game writes a profile: Options after objects that have one of their own, and a string naming the option
  const char *game =
      "{\n\"UI\" : {\n\"Options\" : {\n\"DontShowSkipTunerWarning\" : true\n}\n},\n"
      "\"Name\" : \"a } \\\"DontShowSkipTunerWarning\\\" : true\",\n"
      "\"Options\" : {\n\"DDLevelUpSpeed\" : 1.000000,\n\"GuitarTypeMP\" : \"3+3\",\n\"FlipVideos\" : false\n},\n"
      "\"Stats\" : \n[\n]\n}";
  CHECK(option(game) == -1);

  // on: the first of the profile's options, as the game writes one; off again: the same JSON
  char *on = rsm_profile_option_edit(game, OPTION, 1, &was);
  const char *at = strstr(game, "\"Options\" : {\n\"DD") + 13;
  char want[2048];
  snprintf(want, sizeof want, "%.*s\n\"DontShowSkipTunerWarning\" : true,%s", (int)(at - game), game, at);
  CHECK(on && was == -1 && !strcmp(on, want) && option(on) == 1);
  CHECK(on && rsm_profile_option_edit(on, OPTION, 1, &was) == NULL && was == 1);  // as it is
  char *off = on ? rsm_profile_option_edit(on, OPTION, 0, &was) : NULL;
  CHECK(off && was == 1 && !strcmp(off, game));
  free(off);
  free(on);
  CHECK(rsm_profile_option_edit(game, OPTION, 0, &was) == NULL && was == -1);  // off, and none: nothing changes

  // where the game put it after a save: the last, in the middle, alone; false made true
  const char *last = "{\"Options\":{\"A\":1,\"DontShowSkipTunerWarning\" : true}}";
  off = rsm_profile_option_edit(last, OPTION, 0, &was);
  CHECK(off && was == 1 && !strcmp(off, "{\"Options\":{\"A\":1}}"));
  free(off);
  const char *middle = "{\"Options\":{\"A\":1,\n\"DontShowSkipTunerWarning\":true,\n\"B\":[1,{\"c\":\"}\"}]}}";
  off = rsm_profile_option_edit(middle, OPTION, 0, &was);
  CHECK(off && !strcmp(off, "{\"Options\":{\"A\":1,\n\"B\":[1,{\"c\":\"}\"}]}}"));
  free(off);
  const char *alone = "{\"Options\" : {\n}}";
  on = rsm_profile_option_edit(alone, OPTION, 1, &was);
  CHECK(on && was == -1 && !strcmp(on, "{\"Options\" : {\n\"DontShowSkipTunerWarning\" : true\n}}"));
  off = on ? rsm_profile_option_edit(on, OPTION, 0, &was) : NULL;
  CHECK(off && !strcmp(off, alone));
  free(off);
  free(on);
  on = rsm_profile_option_edit("{\"Options\":{\"DontShowSkipTunerWarning\":false,\"X\":2}}", OPTION, 1, &was);
  CHECK(on && was == 0 && !strcmp(on, "{\"Options\":{\"DontShowSkipTunerWarning\":true,\"X\":2}}"));
  free(on);
  CHECK(option("{\"Options\":{\"DontShowSkipTunerWarningX\":true}}") == -1);  // another option

  // not a profile's options: nothing changes
  CHECK(rsm_profile_option_edit("{\"UI\":{\"Options\":{}}}", OPTION, 1, &was) == NULL && was == -2);
  CHECK(rsm_profile_option_edit("{\"Options\":[]}", OPTION, 1, &was) == NULL && was == -2);
  CHECK(rsm_profile_option_edit("{\"Options\":{\"A\":1 \"B\":2}}", OPTION, 1, &was) == NULL);
  CHECK(rsm_profile_option_edit("{\"Options\":{\"A\":", OPTION, 1, &was) == NULL);

  // the first frame: every profile of the save folder, once
  char dir[] = "/tmp/rsmods-skip-tuner-XXXXXX", path[1024];
  CHECK(mkdtemp(dir) != NULL);
  setenv("HOME", dir, 1);  // no Steam userdata there
  unsetenv("RS_STEAM_DATA_DIR");
  unsetenv("RS_STEAM_ID");
  snprintf(path, sizeof path, "%s/game", dir);
  mkdir(path, 0755);
  CHECK(!chdir(path));
  mkdir("../steam", 0755);
  mkdir("../steam/111", 0755);
  mkdir("../steam/111/221680", 0755);
  mkdir("../steam/111/221680/remote", 0755);
  write_profile_file("../steam/111/221680/remote/LocalProfiles.json", "{\"Profiles\":[]}");
  write_profile_file("../steam/111/221680/remote/AAAA_PRFLDB", game);
  write_profile_file("../steam/111/221680/remote/BBBB_PRFLDB", "{\"Options\":{\"DontShowSkipTunerWarning\":true}}");
  write_file("../steam/111/221680/remote/CCCC_PRFLDB", "not a profile", 13);
  uint8_t before[1024];
  size_t before_n, bn;
  memcpy(before, read_all("../steam/111/221680/remote/BBBB_PRFLDB", &before_n), before_n);

  tick();
  char *a = read_profile_json("../steam/111/221680/remote/AAAA_PRFLDB");
  CHECK(a && option(a) == 1 && !strncmp(a, game, (size_t)(at - game)));
  free(a);
  uint8_t *b = read_all("../steam/111/221680/remote/BBBB_PRFLDB", &bn);
  CHECK(b && bn == before_n && !memcmp(b, before, bn));  // it had it: not written
  uint8_t *c = read_all("../steam/111/221680/remote/CCCC_PRFLDB", &bn);
  CHECK(c && bn == 13 && !memcmp(c, "not a profile", 13));
  CHECK(access("../steam/111/221680/remote/.AAAA_PRFLDB.rearmed-mods", F_OK) != 0);

  g_on = 0;  // the first frame only
  tick();
  a = read_profile_json("../steam/111/221680/remote/AAAA_PRFLDB");
  CHECK(a && option(a) == 1);
  free(a);

  // the next start, off: taken out again, the profile as it was
  apply("../steam/111/221680/remote", "AAAA_PRFLDB", g_test_key, 0);
  apply("../steam/111/221680/remote", "BBBB_PRFLDB", g_test_key, 0);
  a = read_profile_json("../steam/111/221680/remote/AAAA_PRFLDB");
  CHECK(a && !strcmp(a, game));
  free(a);
  a = read_profile_json("../steam/111/221680/remote/BBBB_PRFLDB");
  CHECK(a && !strcmp(a, "{\"Options\":{}}"));
  free(a);

  snprintf(path, sizeof path, "rm -rf '%s'", dir);
  CHECK(system(path) == 0);
  return check_done("skip tuner warning");
}
