#!/bin/sh
# Build rearmed-mods.so, the library for RS Re-ARMed on Linux (x86-64), from the same sources as the Mac's.
#   linux/build.sh              -> build/linux/rearmed-mods.so
#   linux/build.sh --install    also copy it into RS Re-ARMed's mods folder ($RS_NATIVE_HOME/mods, default
#                               ~/.local/share/rs-rearmed/mods). Quit the game first.
# Needs a C compiler and zlib's headers; with FreeType's and fontconfig's (pkg-config freetype2 fontconfig) the
# mods' text shows, and without them the library is built to draw none. What macOS has and Linux has not is in
# linux/ (compat.c behind the headers of linux/compat, overlay.c, platform.c); linux/README.md says what is not
# there yet.
set -eu
export LC_ALL=C
here=$(cd "$(dirname "$0")/.." && pwd)
install=0
[ "${1:-}" = --install ] && install=1
out=$here/build/linux
mkdir -p "$out/obj"
version=$(cat "$here/VERSION")

text=
if pkg-config --exists freetype2 fontconfig 2>/dev/null; then
  text=$(pkg-config --cflags freetype2 fontconfig)
else
  text=-DRSM_NO_TEXT
  echo "no FreeType and fontconfig headers here: this build draws no text" >&2
fi
CC="${CC:-cc} -std=gnu11 -O2 -g -fPIC -Wall -Wno-unused-function -Wno-format-truncation -Wno-unknown-pragmas -Wno-builtin-declaration-mismatch -ffp-contract=off -fno-strict-aliasing -pthread -include $here/linux/compat/rsm_linux.h -I$here/linux/compat -I$here/src -I$here/pitch -I$here/include/rs-rearmed -DREARMED_MODS_VERSION=\"$version\""
# A compiler without #embed (gcc before 15, as on an older system's base): each file the sources embed is written
# out as a list of its bytes (build/linux/embed/<name>.inc), which they include in its place.
if ! printf '#if !defined(__has_embed)\n#error no embed\n#endif\n' | ${CC%% *} -x c -E - >/dev/null 2>&1; then
  mkdir -p "$out/embed"
  grep -ho '#embed "[^"]*"' "$here"/src/*.c | sed 's/^#embed "\(.*\)"$/\1/' | sort -u | while read -r rel; do
    od -An -v -tu1 "$here/src/$rel" | tr -s ' \n' ',,' | sed -e 's/^,//' -e 's/,$//' > "$out/embed/$(basename "$rel").inc"
  done
  CC="$CC -I$out"
  echo "this compiler has no #embed: the embedded files are written out in $out/embed" >&2
fi
objs=""
for c in "$here"/src/*.c "$here/pitch/splice_shift.c" "$here"/linux/*.c; do
  o="$out/obj/$(basename "$c" .c).o"
  case $c in
  */linux/test_*.c) continue ;;  # (test.sh builds and runs them)
  */linux/overlay.c) $CC $text -c "$c" -o "$o" ;;
  *) $CC -c "$c" -o "$o" ;;
  esac
  objs="$objs $o"
done
# (the runtime the library calls is the game program's, found when the program loads it: nothing here to link it to)
${CC%% *} -shared -o "$out/rearmed-mods.so" $objs -lz -lm -ldl -pthread
echo "rearmed-mods $version: $out/rearmed-mods.so"

if [ $install = 1 ]; then
  home=${RS_NATIVE_HOME:-"${XDG_DATA_HOME:-$HOME/.local/share}/rs-rearmed"}
  if pgrep -x rs-rearmed >/dev/null; then echo "quit the game first" >&2; exit 1; fi
  [ -d "$home/game" ] || { echo "no RS Re-ARMed install at $home" >&2; exit 1; }
  mkdir -p "$home/mods"
  # a new file renamed over the old one, never a loaded library overwritten in place
  cp "$out/rearmed-mods.so" "$home/mods/rearmed-mods.so.new"
  mv -f "$home/mods/rearmed-mods.so.new" "$home/mods/rearmed-mods.so"
  echo "installed: $home/mods/rearmed-mods.so"
fi
