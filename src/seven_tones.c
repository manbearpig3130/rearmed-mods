// Seven-String Guitar (seven.h): extended tones, an arrangement's Tone_E..Tone_Z played as its chart changes to them.
// A port of rs-extended-range's tones26 (github.com/SomeeName/rs-extended-range, MIT, by SomeeName: src/features/
// tones/, 1.0.0-beta.7, which runs on the Windows game only); the pure part is seven_tones.h. Both editions: Learn &
// Play's 32-bit game and the Mac's 64-bit one, with the same points and the same handling; the differences are the
// pointer width, the game strings' size and the calls below.
//
// The points (RS Re-ARMed's mids.map, its "Extended tones" section):
//   seven_tone_load          the manifest reader, at an arrangement's Attributes.Tones: its Tone_E..Tone_Z names, and
//                            the definition (the Tones entry with that Key) of each, kept by the arrangement's identity
//   seven_pp1                a song has loaded: its SNG_Song gets a new generation (a song object is reused)
//   seven_tone_register      the session's own registration is done: the extra tones' resources are loaded into a
//                            store of the mod's (the game's registration called on a view of it; never the live one)
//   seven_tone_auto, _setup, _seek, _resume, _override
//                            after the game's timeline lookup (the last change before the song's time): for an
//                            arrangement with extra tones the mod applies the tone itself (the game's full apply,
//                            the player's custom tone in its place as the game does) and hands back an id no switch
//                            case has, with success, so the game neither changes the tone nor falls back to Base.
//                            The Mac calls its tone refresh where Learn & Play has copies of it: there _seek is the
//                            only one of the last four (the others `none`)
//   seven_tone_refresh, seven_tone_refresh_ret
//                            a forced refresh applies a tone without the lookup: at its return the mod looks the tone
//                            up again and applies it (the entry says whether it was forced; the Mac's return has lost
//                            the flag)
// An arrangement without extra tones (every stock one) is left to the game: the lookups answer as before.
//
// The game's functions it calls: tone_apply_def and tone_register_def (Learn & Play: the definition's pointer in esi
// and the player in eax, through rc_call_name_regs of RS Re-ARMed 1.22.0; the Mac: plain SysV calls, the definition's
// place a fourth argument and its reference kept by the caller); the store's records are freed by tone_resources_free
// (Learn & Play, a range) or tone_record_free (the Mac, one each).
#include <dlfcn.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "seven.h"
#include "seven_tones.h"

typedef uint64_t (*call_regs_fn)(const char *, const uint64_t *, int, const uint64_t[8], uint32_t);
static call_regs_fn g_call_regs;
static int g_on;

static void tlog(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void tlog(const char *fmt, ...) {
  char buf[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  rsm_log("seven-string: tones: %s", buf);
}

// ---- guest memory and the game's JSON values
// Guest addresses are kept at 64 bits (the Mac's are host addresses)
static uint8_t *host(uint64_t g) { return g ? RC_HOST(g) : NULL; }
static uint64_t guest(const void *h) { return h ? RC_GUEST(h) : 0; }
static uint8_t *ptr_at(const void *base, int64_t off) { return base ? rc_mod_ptr((const uint8_t *)base + off) : NULL; }
static uint32_t u32_at(const void *base, int64_t off) { return RC_LD(uint32_t, (const uint8_t *)base + off); }
static int psize(void) { return rc_guest_ptr_size; }
// A pointer field of the game's width set to a host pointer (its guest address)
static void put_ptr(uint8_t *field, const void *h) {
  if (psize() == 8)
    RC_ST(uint64_t, field, guest(h));
  else
    RC_ST(uint32_t, field, (uint32_t)guest(h));
}
// A game string's size: its inline mark and that pointer (0x18 in Learn & Play, 0x20 on the Mac)
static int64_t string_size(void) { return RC_OFF(efd_str_inline) + psize(); }

// The names the game is asked for, in its memory: Attributes, Key, CustomTone, the players, the manifest fields
// Tone_E..Tone_Z and the profile's LAS_ToneCustomData_ToneBase..ToneZ
enum { S_ATTRIBUTES, S_KEY, S_CUSTOM, S_PLAYER0, S_PLAYER1, S_FIELD, S_CUSTOM_DATA = S_FIELD + SEVEN_TONE_EXTRA,
       NSTRINGS = S_CUSTOM_DATA + SEVEN_TONE_SLOTS };
#define STRING_SIZE 32
static char *g_strings;
static const char *gstr(int i) { return g_strings + STRING_SIZE * i; }

static int make_strings(void) {
  if (!(g_strings = rc_guest_alloc((size_t)NSTRINGS * STRING_SIZE))) return 0;
  memset(g_strings, 0, (size_t)NSTRINGS * STRING_SIZE);
  strcpy(g_strings + STRING_SIZE * S_ATTRIBUTES, "Attributes");
  strcpy(g_strings + STRING_SIZE * S_KEY, "Key");
  strcpy(g_strings + STRING_SIZE * S_CUSTOM, "CustomTone");
  strcpy(g_strings + STRING_SIZE * S_PLAYER0, "0");
  strcpy(g_strings + STRING_SIZE * S_PLAYER1, "1");
  for (int i = 0; i < SEVEN_TONE_EXTRA; i++)
    seven_tone_field(g_strings + STRING_SIZE * (S_FIELD + i), STRING_SIZE, (uint32_t)(SEVEN_TONE_STOCK + i + 1));
  for (int s = 0; s < SEVEN_TONE_SLOTS; s++) {
    char ext[16];
    seven_tone_extension(ext, sizeof ext, (uint32_t)s);
    snprintf(g_strings + STRING_SIZE * (S_CUSTOM_DATA + s), STRING_SIZE, "LAS_ToneCustomData_%s", ext);
  }
  return 1;
}

static int callable(const void *obj) { return obj && ptr_at(obj, 0); }
static uint8_t *vcall(const void *obj, int64_t slot) {
  return callable(obj) ? RC_HOST(OV_VCALL((uintptr_t)obj, (int)slot)) : NULL;
}
static uint8_t *member(const void *obj, const char *key, int64_t slot) {
  return callable(obj) ? RC_HOST(OV_VCALL((uintptr_t)obj, (int)slot, (uint64_t)(uintptr_t)key)) : NULL;
}
static void add_ref(const void *v) {
  if (callable(v)) OV_VCALL((uintptr_t)v, (int)RC_SLOT(json_node_add_ref));
}
static void release(const void *v) {
  if (callable(v)) OV_VCALL((uintptr_t)v, (int)RC_SLOT(json_node_release));
}

// A game string into out; 0 for a broken or too long one
static int game_string(const void *s, char *out, size_t n) {
  if (!s || !n) return 0;
  uint64_t text, len;
  if (!seven_tone_string(s, guest(s), psize(), RC_OFF(efd_str_size), RC_OFF(efd_str_inline), &text, &len) || len >= n)
    return 0;
  if (len) memcpy(out, host(text), len);
  out[len] = 0;
  return 1;
}

// A member's text (rs-extended-range's Name): the string value of obj's member `key`
static int name_of(const void *obj, const char *key, char *out, size_t n) {
  out[0] = 0;
  uint8_t *value = vcall(member(obj, key, RC_SLOT(json_value_find)), RC_SLOT(json_node_string));
  return value && game_string(ptr_at(value, RC_OFF(json_string_text)), out, n);
}

// An arrangement's Attributes (an object)
static uint8_t *attributes_of(const void *arrangement) {
  return vcall(member(arrangement, gstr(S_ATTRIBUTES), RC_SLOT(json_node_member)), RC_SLOT(json_node_object));
}

// The definition among the Tones whose Key is `key` (case aside), retained; NULL for none or for two (rs-extended-range
// refuses rather than chooses by order)
static uint8_t *definition_of(const void *tones, const char *key) {
  const uint8_t *b = ptr_at(tones, RC_OFF(json_array_items) + RC_OFF(std_vector_begin));
  const uint8_t *e = ptr_at(tones, RC_OFF(json_array_items) + RC_OFF(std_vector_end));
  if (!b || e < b || (e - b) % psize() || (e - b) / psize() > 4096) return NULL;
  uint8_t *found = NULL;
  int matched = 0;
  for (const uint8_t *at = b; at < e; at += psize()) {
    uint8_t *node = rc_mod_ptr(at);
    uint8_t *wrapped = vcall(node, RC_SLOT(json_node_unwrap));
    if (wrapped) {
      node = ptr_at(ptr_at(wrapped, RC_OFF(json_wrapped_ref)), RC_OFF(json_ref_node));
      if (!node) node = ptr_at(wrapped, RC_OFF(json_wrapped_node));
    }
    char name[128];
    if (!name_of(node, gstr(S_KEY), name, sizeof name) || strcasecmp(name, key)) continue;
    if (matched) return NULL;
    matched = 1;
    found = vcall(node, RC_SLOT(json_node_object));
  }
  if (found) add_ref(found);
  return found;
}

// The player's custom tone for a slot (CustomTone/<player>/LAS_ToneCustomData_<extension> of the profile), retained;
// NULL for none
static uint8_t *custom_tone(uint32_t player, uint32_t slot) {
  if (player >= 2 || slot >= SEVEN_TONE_SLOTS) return NULL;
  uint8_t *ctx = ptr_at(ptr_at(ptr_at((const void *)(uintptr_t)RC_GA(tone_context), 0), RC_OFF(tone_context_profiles)),
                        RC_OFF(tone_profiles_root));
  ctx = vcall(member(ctx, gstr(S_CUSTOM), RC_SLOT(json_node_member)), RC_SLOT(json_node_object));
  ctx = vcall(member(ctx, gstr(S_PLAYER0 + (int)player), RC_SLOT(json_node_member)), RC_SLOT(json_node_object));
  uint8_t *obj = vcall(member(ctx, gstr(S_CUSTOM_DATA + (int)slot), RC_SLOT(json_node_member)), RC_SLOT(json_node_object));
  if (obj) add_ref(obj);
  return obj;
}

static uint8_t *tone_manager(void) { return ptr_at((const void *)(uintptr_t)RC_GA(tone_manager), 0); }

// The game's full apply of a definition to a player (what its tone change does for Tone_A..D): 1 when it took. It
// reads the definition through a place of its pointer: Learn & Play's esi, the Mac's fourth argument.
static uint8_t *g_def_cell, *g_reg_cell;  // those places (a pointer each), the apply's and the registration's
static int apply(uint8_t *definition, uint32_t player) {
  uint8_t *manager = tone_manager();
  if (!definition || !manager || player >= 2 || !g_def_cell) return 0;
  put_ptr(g_def_cell, definition);
  int ok;
  if (psize() == 8) {
    const uint64_t args[4] = {(uint64_t)(uintptr_t)manager, player, 3, (uint64_t)(uintptr_t)g_def_cell};
    ok = (rc_call_name("tone_apply_def", args, 4) & 0xff) != 0;
  } else {
    const uint64_t args[3] = {(uint64_t)(uintptr_t)manager, player, 3};
    uint64_t regs[8] = {0};
    regs[6] = (uint64_t)(uintptr_t)g_def_cell;
    ok = (g_call_regs("tone_apply_def", args, 3, regs, 1u << 6) & 0xff) != 0;
  }
  put_ptr(g_def_cell, NULL);
  return ok;
}

// ---- the registration store: a player's extra tones' resources, loaded by the game's registration into records of
// the mod's (rs-extended-range's NativeRegistration)
static uint8_t *g_store[2], *g_fake_manager, *g_view;
static size_t g_view_size;  // the view's records pointer and the bytes before it, at least 0x20
static int g_store_used[2];
static size_t record_size(void) { return 3 * (size_t)psize(); }  // begin, end, capacity

static void store_free(uint32_t player) {
  if (!g_store_used[player]) return;
  g_store_used[player] = 0;
  uint8_t *s = g_store[player];
  if (psize() == 4)  // Learn & Play: the range
    OV_GUEST(tone_resources_free, (uint64_t)(uintptr_t)(s + record_size() * SEVEN_TONE_RECORDS), (uint64_t)(uintptr_t)s);
  else  // the Mac: one record at a time
    for (int r = 0; r < SEVEN_TONE_RECORDS; r++) OV_GUEST(tone_record_free, (uint64_t)(uintptr_t)(s + record_size() * r));
  memset(s, 0, record_size() * SEVEN_TONE_RECORDS);
}

static int store_register(uint8_t *definition, uint32_t player, uint32_t slot) {
  if (!definition || player >= 2 || slot < 5 || slot >= SEVEN_TONE_SLOTS || !g_store[player] || !g_reg_cell) return 0;
  uint8_t *s = g_store[player];
  // The game reads the manager's store and the store's records only: a view, moved on so that its slot 0 is the
  // record of this slot
  memset(g_view, 0, g_view_size);
  put_ptr(g_view + RC_OFF(tone_store_records), s + record_size() * seven_tone_store_shift(player, slot));
  put_ptr(g_fake_manager + RC_OFF(tone_manager_store), g_view);
  g_store_used[player] = 1;
  if (psize() == 8) {  // the Mac: the definition's place; the caller keeps its reference
    put_ptr(g_reg_cell, definition);
    const uint64_t args[4] = {(uint64_t)(uintptr_t)g_fake_manager, (uint64_t)(uintptr_t)g_reg_cell, player, 0};
    rc_call_name("tone_register_def", args, 4);
    put_ptr(g_reg_cell, NULL);
  } else {  // Learn & Play: the definition by value, a reference the registration takes; the player in eax
    add_ref(definition);
    const uint64_t args[3] = {(uint64_t)(uintptr_t)g_fake_manager, (uint64_t)(uintptr_t)definition, 0};
    uint64_t regs[8] = {0};
    regs[0] = player;
    g_call_regs("tone_register_def", args, 3, regs, 1u << 0);
  }
  const uint8_t *r = s + record_size() * seven_tone_store_record(player, slot);
  const uint64_t begin = seven_tone_ptr(r, psize()), end = seven_tone_ptr(r + psize(), psize()),
                 cap = seven_tone_ptr(r + 2 * psize(), psize());
  return end >= begin && cap >= end && (end - begin) % (uint64_t)psize() == 0;
}

// ---- the arrangements with extra tones, by identity, from the manifest reader (any thread)
typedef struct {
  uint32_t id[4];
  uint32_t extra;  // bit i: Tone_(E + i) named
  char key[SEVEN_TONE_EXTRA][64];
  uint8_t *def[SEVEN_TONE_EXTRA];  // retained; NULL for a missing or ambiguous Key
  int refs;                        // the table's and the players'
} arrangement;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static arrangement **g_arr;
static int g_narr, g_carr;
// The songs loaded, a generation each (rs-extended-range's SNG marker)
#define SONGS 32
static struct {
  uint64_t song;
  uint64_t generation;
} g_songs[SONGS];
static uint64_t g_generation;

static void arr_unref(arrangement *a) {
  if (!a) return;
  pthread_mutex_lock(&g_lock);
  const int last = --a->refs == 0;
  pthread_mutex_unlock(&g_lock);
  if (!last) return;
  for (int i = 0; i < SEVEN_TONE_EXTRA; i++) release(a->def[i]);  // outside the lock: the game's code
  free(a);
}

// a (NULL: none) becomes the arrangement of its identity
static void arr_put(const uint32_t id[4], arrangement *a) {
  arrangement *old = NULL;
  pthread_mutex_lock(&g_lock);
  for (int i = 0; i < g_narr; i++)
    if (!memcmp(g_arr[i]->id, id, 16)) {
      old = g_arr[i];
      g_arr[i] = g_arr[--g_narr];
      break;
    }
  if (a) {
    if (g_narr == g_carr) {
      const int c = g_carr ? 2 * g_carr : 16;
      arrangement **n = realloc(g_arr, (size_t)c * sizeof *n);
      if (n) g_arr = n, g_carr = c;
    }
    if (g_narr < g_carr) {
      a->refs = 1;
      g_arr[g_narr++] = a;
      a = NULL;
    }
  }
  pthread_mutex_unlock(&g_lock);
  if (a) {  // no room: as if it had no extra tones
    a->refs = 1;
    arr_unref(a);
  }
  arr_unref(old);
}

static void on_load(rc_mid_frame *f, void *user) {
  (void)user;
  if (!g_on || !seven_on) return;
  uint8_t *tones = (uint8_t *)(uintptr_t)SEVEN_GET(f, "tones");
  uint8_t *arr_json = (uint8_t *)(uintptr_t)SEVEN_GET(f, "arrangement");
  const uint32_t id[4] = {(uint32_t)SEVEN_GET(f, "id0"), (uint32_t)SEVEN_GET(f, "id1"), (uint32_t)SEVEN_GET(f, "id2"),
                          (uint32_t)SEVEN_GET(f, "id3")};
  uint8_t *attrs = tones ? attributes_of(arr_json) : NULL;
  arrangement *a = attrs ? calloc(1, sizeof *a) : NULL;
  if (a) {
    memcpy(a->id, id, sizeof a->id);
    int missing = 0;
    for (int i = 0; i < SEVEN_TONE_EXTRA; i++) {
      if (!name_of(attrs, gstr(S_FIELD + i), a->key[i], sizeof a->key[i]) || !a->key[i][0]) continue;
      a->extra |= 1u << i;
      if (!(a->def[i] = definition_of(tones, a->key[i]))) missing++;
    }
    if (a->extra) {
      char letters[3 * SEVEN_TONE_EXTRA];
      seven_tone_letters(letters, sizeof letters, a->extra);
      tlog("arrangement %08x%08x%08x%08x: extra tones %s%s", id[0], id[1], id[2], id[3], letters,
           missing ? ", some without a definition among its Tones (missing or named twice): those are not played" : "");
    } else {
      free(a);
      a = NULL;
    }
  }
  arr_put(id, a);
}

static void on_song(rc_mid_frame *f, void *user) {
  (void)user;
  if (!g_on || !seven_on) return;
  const uint64_t song = guest((void *)(uintptr_t)SEVEN_GET(f, "song"));
  if (!song) return;
  pthread_mutex_lock(&g_lock);
  int slot = -1;
  for (int i = 0; i < SONGS && slot < 0; i++)
    if (g_songs[i].song == song) slot = i;
  if (slot < 0) {  // the oldest goes
    slot = 0;
    for (int i = 1; i < SONGS; i++)
      if (g_songs[i].generation < g_songs[slot].generation) slot = i;
  }
  g_songs[slot].song = song;
  g_songs[slot].generation = ++g_generation;
  pthread_mutex_unlock(&g_lock);
}

// ---- a player's playback (the game thread's)
typedef struct {
  uint64_t song, session;
  uint64_t generation;
  uint32_t id[4];
  arrangement *arr;      // a reference, NULL when it has no extra tones
  const char *inactive;  // why the mod leaves it to the game; NULL: the mod plays its tones
  int first_event, registered;
  int again;  // the forced applies of an unchanged tone logged so far (a few: they are the refreshes)
  seven_tone_choice choice;
} playback;
static playback g_play[2];

static void playback_clear(playback *p, uint32_t player) {
  arr_unref(p->arr);
  if (p->choice.custom) release(host(p->choice.custom));
  store_free(player);
  memset(p, 0, sizeof *p);
  seven_tone_choice_reset(&p->choice);
}

static arrangement *find(const uint8_t *session, uint64_t song, uint64_t *generation, uint32_t id[4],
                         const char **inactive) {
  memcpy(id, session + RC_OFF(tone_session_arrangement), 16);
  arrangement *a = NULL;
  int seen = 0;
  *generation = 0;
  pthread_mutex_lock(&g_lock);
  for (int i = 0; i < SONGS; i++)
    if (song && g_songs[i].song == song) *generation = g_songs[i].generation, seen = 1;
  for (int i = 0; i < g_narr; i++)
    if (!memcmp(g_arr[i]->id, id, 16)) {
      a = g_arr[i];
      a->refs++;
    }
  pthread_mutex_unlock(&g_lock);
  *inactive = !a ? "no extra tones" : !seen ? "its song's load was not seen" : NULL;
  return a;
}

static playback *observe(const uint8_t *session, uint64_t song, uint32_t player, int event, uint32_t raw) {
  uint64_t generation;
  uint32_t id[4];
  const char *inactive;
  arrangement *a = find(session, song, &generation, id, &inactive);
  playback *p = &g_play[player];
  const uint64_t s = guest(session);
  const int load = p->song != song || p->generation != generation || p->session != s || memcmp(p->id, id, 16);
  if (load || p->arr != a || p->inactive != inactive) {
    const int first = !load && p->first_event;
    playback_clear(p, player);
    p->song = song;
    p->session = s;
    p->generation = generation;
    memcpy(p->id, id, 16);
    p->arr = a;
    p->inactive = inactive;
    p->first_event = first;
    if (inactive) {
      if (strcmp(inactive, "no extra tones"))
        tlog("player %u's arrangement %08x%08x%08x%08x: left to the game (%s)", player + 1, id[0], id[1], id[2], id[3],
             inactive);
    } else {
      char letters[3 * SEVEN_TONE_EXTRA];
      seven_tone_letters(letters, sizeof letters, a->extra);
      tlog("player %u's arrangement %08x%08x%08x%08x: extra tones %s, played by the mod", player + 1, id[0], id[1],
           id[2], id[3], letters);
    }
  } else {
    arr_unref(a);  // the playback has its own reference
  }
  if (event && !p->first_event && !p->inactive) {
    p->first_event = 1;
    tlog("player %u: the first tone change, %u at %.3f s", player + 1, raw,
         (double)RC_LD(float, session + RC_OFF(tone_session_time)));
  }
  return p;
}

static void register_extras(playback *p, uint32_t player) {
  if (p->inactive || p->registered) return;
  p->registered = 1;
  const int manager = tone_manager() != NULL;
  for (int i = 0; i < SEVEN_TONE_EXTRA; i++) {
    if (!(p->arr->extra >> i & 1)) continue;
    const uint32_t slot = (uint32_t)(SEVEN_TONE_STOCK + i + 1);
    const int ok = manager && store_register(p->arr->def[i], player, slot);
    tlog("player %u: Tone_%c (%s) registered: %s", player + 1, 'E' + i, p->arr->key[i],
         ok ? "yes" : !p->arr->def[i] ? "no, it has no definition" : !manager ? "no, no tone system" : "no, the game refused it");
  }
}

// The definition of tone `id` and its key: an extra tone's from the manifest, Base and A..D the session's own
static uint8_t *definition(const playback *p, const uint8_t *session, uint32_t id, char *key, size_t n) {
  key[0] = 0;
  if (id >= SEVEN_TONE_STOCK && id < SEVEN_TONE_IDS) {
    snprintf(key, n, "%s", p->arr->key[id - SEVEN_TONE_STOCK]);
    return p->arr->def[id - SEVEN_TONE_STOCK];
  }
  const uint32_t index = seven_tone_slot(id);
  if (index > SEVEN_TONE_STOCK) return NULL;
  game_string(session + RC_OFF(tone_session_keys) + string_size() * index, key, n);
  return ptr_at(session, RC_OFF(tone_session_defs) + psize() * (int64_t)index);
}

static void tone_name(char *out, size_t n, uint32_t id) {
  if (id == SEVEN_TONE_BASE) snprintf(out, n, "Tone_Base");
  else if (id < SEVEN_TONE_IDS) snprintf(out, n, "Tone_%c", 'A' + (int)id);
  else snprintf(out, n, "tone %u", id);
}

// rs-extended-range's Handle: 1 when the mod owns the lookup (an arrangement with extra tones), whatever came of it
static int handle(uint8_t *session, int event, uint32_t raw, int force) {
  if (!session) return 0;
  const uint32_t player = u32_at(session, RC_OFF(tone_session_player));
  if (player >= 2) return 0;
  const uint64_t song = guest(ptr_at(session, RC_OFF(tone_session_song)));
  playback *p = observe(session, song, player, event, raw);
  if (p->inactive) return 0;
  register_extras(p, player);
  const uint64_t s = guest(session);
  const uint32_t id = seven_tone_select(event, raw), rejected = event ? raw : SEVEN_TONE_BASE;
  uint8_t *custom = seven_tone_declared(id, p->arr->extra) ? custom_tone(player, seven_tone_slot(id)) : NULL;
  const uint64_t c = guest(custom);
  if (!seven_tone_needs(&p->choice, s, id, force, c)) {
    release(custom);
    return 1;
  }
  char key[128] = "", name[16];
  uint8_t *def = custom ? custom : id == SEVEN_TONE_NONE ? NULL : definition(p, session, id, key, sizeof key);
  if (custom) name_of(custom, gstr(S_KEY), key, sizeof key);
  const int changed = seven_tone_changed(&p->choice, s, id, c);
  tone_name(name, sizeof name, rejected);
  if (def && apply(def, player)) {
    if (c != p->choice.custom) {
      if (p->choice.custom) release(host(p->choice.custom));
    } else {
      release(custom);  // the same custom tone: one reference is enough
    }
    seven_tone_applied(&p->choice, s, id, c);
    if (changed)
      tlog("player %u: %s applied (%s%s)", player + 1, name, key, custom ? ", the player's custom tone" : "");
    else if (force && p->again < 16 && ++p->again)  // a refresh, a resume, a seek: the same tone again
      tlog("player %u: %s applied again (%s%s)%s", player + 1, name, key, custom ? ", the player's custom tone" : "",
           p->again == 16 ? "; no more of these lines for this song" : "");
  } else {
    release(custom);
    if (seven_tone_failed(&p->choice, rejected, guest(def)))
      tlog("player %u: %s not applied (%s)", player + 1, name,
           !def ? "the arrangement has no such tone" : "the game's apply refused it");
  }
  return 1;
}

// ---- the points
// The five lookups have the same values in the same order (session, found, id), so one function reads them all
static void lookup(rc_mid_frame *f, int automatic) {
  if (!g_on || !seven_on) return;
  uint8_t *session = (uint8_t *)(uintptr_t)SEVEN_GET(f, "session");
  const uint32_t found = (uint32_t)SEVEN_GET(f, "found"), raw = (uint32_t)SEVEN_GET(f, "id");
  if (!handle(session, (found & 0xff) != 0, raw, !automatic)) return;
  SEVEN_SET(f, "id", SEVEN_TONE_NONE);  // no switch case: the game does nothing more
  SEVEN_SET(f, "found", (found & ~0xffu) | 1);  // and found: no fall back to Base
}
static void on_auto(rc_mid_frame *f, void *u) { (void)u; lookup(f, 1); }
static void on_other(rc_mid_frame *f, void *u) { (void)u; lookup(f, 0); }

// The tone refresh's entry: whether it is forced, for its return (the Mac's return has lost the flag; both games' points
// are the same). A thread's refreshes in a stack of their own, in case one runs inside another.
#define REFRESH_DEPTH 4
static __thread struct {
  uint64_t session;
  int force;
} t_refresh[REFRESH_DEPTH];
static __thread int t_refresh_depth;

static void on_refresh_entry(rc_mid_frame *f, void *user) {
  (void)user;
  if (!g_on || !seven_on) return;
  const int d = t_refresh_depth < REFRESH_DEPTH ? t_refresh_depth : REFRESH_DEPTH - 1;  // a lost return: the top reused
  t_refresh[d].session = guest((void *)(uintptr_t)SEVEN_GET(f, "session"));
  t_refresh[d].force = ((uint32_t)SEVEN_GET(f, "force") & 0xff) != 0;
  t_refresh_depth = d + 1;
}

// Whether the refresh of `session` returning now was forced (its entry's, taken off the stack)
static int refresh_forced(uint64_t session) {
  for (int d = t_refresh_depth; d-- > 0;)
    if (t_refresh[d].session == session) {
      const int force = t_refresh[d].force;
      t_refresh_depth = d;
      return force;
    }
  return 0;
}

// A forced refresh applied the tone the session holds; the timeline's tone again
static void on_refresh(rc_mid_frame *f, void *user) {
  (void)user;
  if (!g_on || !seven_on) return;
  uint8_t *session = (uint8_t *)(uintptr_t)SEVEN_GET(f, "session");
  if (!session || !refresh_forced(guest(session))) return;
  const uint8_t *song = ptr_at(session, RC_OFF(tone_session_song));
  const uint8_t *b = ptr_at(song, RC_OFF(sng_song_tones) + RC_OFF(std_vector_begin));
  const uint8_t *e = ptr_at(song, RC_OFF(sng_song_tones) + RC_OFF(std_vector_end));
  if (!b || e < b || (e - b) % 8 || (e - b) / 8 > 1000000) return;
  uint32_t raw = 0;
  const int event = seven_tone_at(b, (size_t)(e - b) / 8, RC_LD(float, session + RC_OFF(tone_session_time)), &raw);
  handle(session, event, raw, 1);
}

static void on_register(rc_mid_frame *f, void *user) {
  (void)user;
  if (!g_on || !seven_on) return;
  uint8_t *session = (uint8_t *)(uintptr_t)SEVEN_GET(f, "session");
  if (!session) return;
  const uint32_t player = u32_at(session, RC_OFF(tone_session_player));
  if (player >= 2) return;
  playback *p = observe(session, guest(ptr_at(session, RC_OFF(tone_session_song))), player, 0, 0);
  register_extras(p, player);
}

int seven_tones_init(void) {
  static const struct seven_point pts[] = {
      {"seven_tone_load", on_load, 0},         {"seven_pp1", on_song, 0},            {"seven_tone_register", on_register, 0},
      {"seven_tone_auto", on_auto, 0},         {"seven_tone_setup", on_other, 0},    {"seven_tone_seek", on_other, 0},
      {"seven_tone_resume", on_other, 0},      {"seven_tone_override", on_other, 0}, {"seven_tone_refresh", on_refresh_entry, 0},
      {"seven_tone_refresh_ret", on_refresh, 0},
  };
  const int wide = psize() == 8;  // the Mac: plain calls; Learn & Play: the definition in esi, the player in eax
  if (!wide && !(g_call_regs = (call_regs_fn)dlsym(RTLD_DEFAULT, "rc_call_name_regs"))) {
    rsm_log("seven-string: extended tones (Tone_E..Tone_Z) off: this RS Re-ARMed cannot call the game's tone apply");
    return 0;
  }
  if (!seven_mids_optional("extended tones (Tone_E..Tone_Z)", pts, (int)(sizeof pts / sizeof *pts))) return 0;
  // Every offset and slot the part reads: a missing one is RC_NO_OFF, which would be read as an address
  if (!RC_ADDR(tone_apply_def) || !RC_ADDR(tone_register_def) ||
      !(wide ? RC_ADDR(tone_record_free) : RC_ADDR(tone_resources_free)) || !RC_ADDR(tone_manager) ||
      !RC_ADDR(tone_context) || !RC_HAS_OFF(tone_session_defs) || !RC_HAS_OFF(tone_session_keys) ||
      !RC_HAS_OFF(tone_session_arrangement) || !RC_HAS_OFF(tone_session_player) || !RC_HAS_OFF(tone_session_song) ||
      !RC_HAS_OFF(tone_session_time) || !RC_HAS_OFF(tone_context_profiles) || !RC_HAS_OFF(tone_profiles_root) ||
      !RC_HAS_OFF(tone_manager_store) || !RC_HAS_OFF(tone_store_records) || !RC_HAS_OFF(json_node_string_slot) ||
      !RC_HAS_OFF(json_node_add_ref_slot) || !RC_HAS_OFF(json_node_release_slot) ||
      !RC_HAS_OFF(json_node_member_slot) || !RC_HAS_OFF(json_node_object_slot) ||
      !RC_HAS_OFF(json_node_unwrap_slot) || !RC_HAS_OFF(json_value_find_slot) || !RC_HAS_OFF(json_array_items) ||
      !RC_HAS_OFF(json_string_text) || !RC_HAS_OFF(json_wrapped_ref) || !RC_HAS_OFF(json_ref_node) ||
      !RC_HAS_OFF(json_wrapped_node) || !RC_HAS_OFF(std_vector_begin) || !RC_HAS_OFF(std_vector_end) ||
      !RC_HAS_OFF(sng_song_tones) || !RC_HAS_OFF(efd_str_size) || !RC_HAS_OFF(efd_str_inline)) {
    rsm_log("seven-string: extended tones (Tone_E..Tone_Z) off: this game's tables lack some of their names");
    return 0;
  }
  const size_t store = record_size() * SEVEN_TONE_RECORDS, manager = (size_t)RC_OFF(tone_manager_store) + 8;
  g_view_size = (size_t)RC_OFF(tone_store_records) + 8 > 0x20 ? (size_t)RC_OFF(tone_store_records) + 8 : 0x20;
  if (!make_strings() || !(g_def_cell = rc_guest_alloc(8)) || !(g_reg_cell = rc_guest_alloc(8)) ||
      !(g_fake_manager = rc_guest_alloc(manager)) || !(g_view = rc_guest_alloc(g_view_size)) ||
      !(g_store[0] = rc_guest_alloc(store)) || !(g_store[1] = rc_guest_alloc(store))) {
    rsm_log("seven-string: extended tones (Tone_E..Tone_Z) off: no game memory");
    return 0;
  }
  memset(g_def_cell, 0, 8);
  memset(g_reg_cell, 0, 8);
  memset(g_fake_manager, 0, manager);
  memset(g_store[0], 0, store);
  memset(g_store[1], 0, store);
  for (int i = 0; i < 2; i++) seven_tone_choice_reset(&g_play[i].choice);
  g_on = 1;
  rsm_log("seven-string: extended tones (Tone_E..Tone_Z): on");
  return 0;
}
