#!/bin/sh
# Runs the tests: the library's (tests/, no game needed), the app's (gui/Tests) and the Linux settings app's
# (linux/gui/test_gui.py, which holds its lists to the Mac app's sources). On Linux: the library's, built with what
# linux/ has in macOS's place, that code's own test (linux/test_compat.c) and the Linux settings app's; the Mac's alone
# (Song Stems' index, Tone Host's settings, the app) are left out.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=$here/build/tests
mkdir -p "$out"
mac=1
[ "$(uname -s)" = Linux ] && mac=0
if [ $mac = 1 ]; then
  cc="clang -arch arm64 -g -Wall -Wno-unused-function -I$here/src -I$here/include/rs-rearmed -I$here/tests -DREARMED_MODS_VERSION=\"test\""
else
  # (compat.o with every test: the ones that read a profile or an archive use its cipher)
  cc="${CC:-cc} -std=gnu11 -g -Wall -Wno-unused-function -Wno-format-truncation -Wno-unknown-pragmas -Wno-builtin-declaration-mismatch -pthread -include $here/linux/compat/rsm_linux.h -I$here/linux/compat -I$here/src -I$here/include/rs-rearmed -I$here/tests -DREARMED_MODS_VERSION=\"test\""
  # (plain char signed on arm64, as linux/build.sh builds the library there)
  case $(${CC:-cc} -dumpmachine 2>/dev/null) in aarch64*) cc="$cc -fsigned-char" ;; esac
  $cc -O2 -c "$here/linux/compat.c" -o "$out/compat.o"
  text=-DRSM_NO_TEXT  # (as linux/build.sh decides it)
  if ! command -v pkg-config >/dev/null; then
    echo "no pkg-config here to find FreeType's and fontconfig's headers with: test_compat draws no text" >&2
  elif pkg-config --exists freetype2 fontconfig 2>/dev/null; then
    text=$(pkg-config --cflags freetype2 fontconfig)
  else
    echo "no FreeType and fontconfig headers here: test_compat draws no text" >&2
  fi
  $cc -O2 $text "$here/linux/test_compat.c" "$here/linux/overlay.c" "$out/compat.o" -lz -lm -ldl -o "$out/test_compat"
  "$out/test_compat"
  # (and the math library, which macOS has in its C library: named before the sources, so kept whether or not
  # anything has asked for it yet)
  cc="$cc $out/compat.o -Wl,--no-as-needed -lm"
fi
# The Linux settings app (linux/gui), on either system: its lists against the Mac app's sources, so that a mod added to
# the Mac app and not to it fails here, and its window where there are GTK 3 and a display (linux/container-build.sh
# --test gives it a virtual one, where a window test that can't make its window fails)
python3 "$here/linux/gui/test_gui.py"

$cc "$here/tests/test_ini.c" "$here/src/rsmods_ini.c" -o "$out/test_ini"
# (Sunlight's grades, the same on both: the Mac shows them with Core Image, Linux with RS Re-ARMed's rs_picture_grade)
if [ $mac = 1 ]; then
  $cc "$here/tests/test_sunlight.c" -lobjc -framework CoreFoundation -framework CoreGraphics -o "$out/test_sunlight"
else
  $cc "$here/tests/test_sunlight.c" -o "$out/test_sunlight"
fi
$cc "$here/tests/test_colors.c" -o "$out/test_colors"
$cc "$here/tests/test_gate.c" -o "$out/test_gate"
$cc "$here/tests/test_gain.c" -o "$out/test_gain"
$cc -O1 "$here/tests/test_level.c" -o "$out/test_level"
$cc "$here/tests/test_places.c" -o "$out/test_places"
$cc "$here/tests/test_stems.c" -o "$out/test_stems"
$cc -O2 -I"$here/pitch" "$here/tests/test_splice_shift.c" "$here/pitch/splice_shift.c" -o "$out/test_splice_shift"
stems_index="$here/tests/test_stems_index.c $here/src/stems_index.c $here/src/song_info.c $here/src/rsmods_files.c $here/src/rsmods_tuning.c $here/src/seven_native_core.c"
# (Song Stems' index is not run on Linux: its helper is a Mac program; tests/rc_file.c is RS Re-ARMed's file layer
# as its Mac release has it; and the test counts on the order a Mac's file system lists a folder in)
[ $mac = 0 ] || $cc $stems_index "$here/tests/rc_file.c" -lz -o "$out/test_stems_index"
[ $mac = 0 ] || $cc -DNO_LAYER $stems_index -lz -o "$out/test_stems_index_plain"
$cc -O1 "$here/tests/test_tuning.c" "$here/src/rsmods_tuning.c" "$here/src/seven_native_core.c" -lz -o "$out/test_tuning"
$cc "$here/tests/test_pitch_auto.c" "$here/src/rsmods_tuning.c" "$here/src/seven_native_core.c" -lz -o "$out/test_pitch_auto"
$cc "$here/tests/test_profiles.c" "$here/src/rsmods_profiles.c" -lz -o "$out/test_profiles"
$cc "$here/tests/test_song_lists.c" "$here/src/rsmods_profiles.c" -lz -o "$out/test_song_lists"
$cc "$here/tests/test_song_list_titles.c" -o "$out/test_song_list_titles"
$cc -DGUEST32 "$here/tests/test_song_list_titles.c" -o "$out/test_song_list_titles32"
$cc -O1 "$here/tests/test_7z.c" "$here/src/rsmods_7z.c" -lz -o "$out/test_7z"
$cc "$here/tests/test_cache.c" "$here/src/rsmods_cache.c" -o "$out/test_cache"
$cc "$here/tests/test_song_info.c" "$here/src/song_info.c" "$here/src/rsmods_files.c" "$here/src/rsmods_tuning.c" "$here/src/seven_native_core.c" -lz -o "$out/test_song_info"
$cc "$here/tests/test_discord.c" "$here/src/discord_ipc.c" -o "$out/test_discord"
$cc "$here/tests/test_song_plan.c" "$here/src/song_plan.c" -o "$out/test_song_plan"
$cc "$here/tests/test_fifo_writer.c" -o "$out/test_fifo_writer"
$cc "$here/tests/test_seven_grid_math.c" -lm -o "$out/test_seven_grid_math"
$cc "$here/tests/test_seven_barre.c" -o "$out/test_seven_barre"
$cc "$here/tests/test_seven_chmatch.c" -o "$out/test_seven_chmatch"
$cc "$here/tests/test_song_key.c" "$here/src/song_harmony.c" "$here/src/song_key.c" "$here/src/song_sng.c" "$here/src/rsmods_tuning.c" "$here/src/seven_native_core.c" -lz -o "$out/test_song_key"
# the two real RS Extended Range packages, from $RSXR_FIXTURES or ~/Downloads (skipped when absent)
$cc "$here/tests/test_seven_fixtures.c" "$here/src/song_harmony.c" "$here/src/song_key.c" "$here/src/song_sng.c" "$here/src/rsmods_tuning.c" "$here/src/seven_native_core.c" -lz -o "$out/test_seven_fixtures"
$cc "$here/tests/test_seven_native.c" -o "$out/test_seven_native"
$cc -DGUEST32 "$here/tests/test_seven_native.c" -o "$out/test_seven_native32"
$cc "$here/tests/test_seven_pitch.c" -o "$out/test_seven_pitch"
$cc "$here/tests/test_seven_names.c" -o "$out/test_seven_names"
$cc "$here/tests/test_seven_tones.c" -o "$out/test_seven_tones"
$cc "$here/tests/test_seven_model.c" "$here/src/seven_model.c" -o "$out/test_seven_model"
# Wave 2's tests of the packages: tests/test_<name>.link, if there, lists the extra sources and flags of its build
# (paths from the repository's root; a package writes it instead of editing this file)
for n in seven_bass seven_spacing seven_arrangements seven_colours seven_headstock; do
  link=
  if [ -f "$here/tests/test_$n.link" ]; then
    for w in $(cat "$here/tests/test_$n.link"); do
      case $w in
      -*) link="$link $w" ;;
      *) link="$link $here/$w" ;;
      esac
    done
  fi
  $cc "$here/tests/test_$n.c" $link -o "$out/test_$n"
done
"$out/test_seven_model"
for n in seven_bass seven_spacing seven_arrangements seven_colours seven_headstock; do "$out/test_$n"; done
"$out/test_ini"
"$out/test_colors"
"$out/test_gate"
"$out/test_gain"
"$out/test_level"
"$out/test_places"
"$out/test_stems"
"$out/test_splice_shift"
[ $mac = 0 ] || "$out/test_stems_index"
[ $mac = 0 ] || "$out/test_stems_index_plain"
"$out/test_sunlight"
"$out/test_tuning"
"$out/test_pitch_auto"
"$out/test_profiles"
"$out/test_song_lists"
"$out/test_song_list_titles"
"$out/test_song_list_titles32"
"$out/test_7z"
"$out/test_cache"
"$out/test_song_info"
"$out/test_discord"
"$out/test_song_plan"
"$out/test_fifo_writer"
"$out/test_song_key"
"$out/test_seven_native"
"$out/test_seven_native32"
"$out/test_seven_fixtures"
"$out/test_seven_grid_math"
"$out/test_seven_barre"
"$out/test_seven_chmatch"
"$out/test_seven_pitch"
"$out/test_seven_names"
"$out/test_seven_tones"
[ $mac = 1 ] || exit 0
"$here/tests/test_tonehost_migrate.sh"

cd "$here/gui"
swift test
