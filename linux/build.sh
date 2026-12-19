#!/bin/sh
# Build rearmed-mods.so, the library for RS Re-ARMed on Linux (x86-64, or arm64 for Learn & Play), from the same
# sources as the Mac's.
#   linux/build.sh              -> build/linux/rearmed-mods.so
#   linux/build.sh --install    also copy it into RS Re-ARMed's mods folders, of each edition installed: the Mac
#                               game's <home>/mods, Learn & Play's <home>/learn-play/mods (home: $RS_NATIVE_HOME,
#                               default ~/.local/share/rs-rearmed); on arm64, Learn & Play's alone. Quit the game first.
# Needs a C compiler and zlib's headers; with FreeType's and fontconfig's, and pkg-config to find them (pkg-config
# freetype2 fontconfig), the mods' text shows, and without them the library is built to draw none. What macOS has
# and Linux has not is in linux/ (compat.c behind the headers of linux/compat, overlay.c, platform.c);
# linux/README.md says what is not there yet.
set -eu
export LC_ALL=C
here=$(cd "$(dirname "$0")/.." && pwd)
install=0
[ "${1:-}" = --install ] && install=1
out=$here/build/linux
mkdir -p "$out/obj"
version=$(cat "$here/VERSION")

text=-DRSM_NO_TEXT
if ! command -v pkg-config >/dev/null; then
  echo "no pkg-config here to find FreeType's and fontconfig's headers with: this build draws no text" >&2
elif pkg-config --exists freetype2 fontconfig 2>/dev/null; then
  text=$(pkg-config --cflags freetype2 fontconfig)
else
  echo "no FreeType and fontconfig headers here: this build draws no text" >&2
fi
# (CC may be more than one word, as "ccache gcc": it is left unquoted where it runs)
cc=${CC:-cc}
# -fvisibility=hidden: the program offers its own names (-rdynamic) and loads the library into the same scope
# (RTLD_GLOBAL), where a name both have is the program's, for the library's own calls too (RS Re-ARMed has a
# copyfile). So the library offers none but rc_mod_abi (rc_mod.h).
cflags="-std=gnu11 -O2 -g -fPIC -fvisibility=hidden -Wall -Wno-unused-function -Wno-format-truncation -Wno-unknown-pragmas -Wno-builtin-declaration-mismatch -ffp-contract=off -fno-strict-aliasing -pthread -include $here/linux/compat/rsm_linux.h -I$here/linux/compat -I$here/src -I$here/pitch -I$here/include/rs-rearmed -DREARMED_MODS_VERSION=\"$version\""
# arm64 (the compiler's machine, so that a cross compiler builds for it too): plain char is unsigned there and signed
# on the Mac, where the sources are written and tried, and in RS Re-ARMed's arm64 build, so it is made signed.
case $($cc -dumpmachine 2>/dev/null) in aarch64*) cflags="$cflags -fsigned-char" ;; esac
# A compiler without #embed (gcc before 15, as on an older system's base): each file the sources embed is written
# out as a list of its bytes (build/linux/embed/<name>.inc), which they include in its place.
if ! printf '#if !defined(__has_embed)\n#error no embed\n#endif\n' | $cc -x c -E - >/dev/null 2>&1; then
  mkdir -p "$out/embed"
  grep -ho '#embed "[^"]*"' "$here"/src/*.c | sed 's/^#embed "\(.*\)"$/\1/' | sort -u | while read -r rel; do
    od -An -v -tu1 "$here/src/$rel" | tr -s ' \n' ',,' | sed -e 's/^,//' -e 's/,$//' > "$out/embed/$(basename "$rel").inc"
  done
  cflags="$cflags -I$out"
  echo "this compiler has no #embed: the embedded files are written out in $out/embed" >&2
fi
objs=""
for c in "$here"/src/*.c "$here/pitch/splice_shift.c" "$here"/linux/*.c; do
  o="$out/obj/$(basename "$c" .c).o"
  case $c in
  */linux/test_*.c) continue ;;  # (test.sh builds and runs them)
  */linux/overlay.c) $cc $cflags $text -c "$c" -o "$o" ;;
  *) $cc $cflags -c "$c" -o "$o" ;;
  esac
  objs="$objs $o"
done
# (the runtime the library calls is the game program's, found when the program loads it: nothing here to link it to;
# -Bsymbolic-functions: a call to one of its own functions is to its own, should one ever be offered)
$cc -shared -Wl,-Bsymbolic-functions -o "$out/rearmed-mods.so" $objs -lz -lm -ldl -pthread
echo "rearmed-mods $version: $out/rearmed-mods.so"

if [ $install = 1 ]; then
  home=${RS_NATIVE_HOME:-"${XDG_DATA_HOME:-$HOME/.local/share}/rs-rearmed"}
  # (the Mac game's program, Learn & Play's)
  if pgrep -x rs-rearmed >/dev/null || pgrep -x rs2014_lp >/dev/null; then echo "quit the game first" >&2; exit 1; fi
  # (on arm64 RS Re-ARMed is Learn & Play alone: the Mac game's x86-64 code runs as it is, on x86-64 only)
  # (the editions as the arguments, so that a home with a space in its name stays one word)
  set -- "$home" "$home/learn-play"
  [ "$(uname -m)" != aarch64 ] || set -- "$home/learn-play"
  found=0
  for edition in "$@"; do [ ! -d "$edition/game" ] || found=1; done
  [ $found = 1 ] || { echo "no RS Re-ARMed install at $home" >&2; exit 1; }
  for edition in "$@"; do
    [ -d "$edition/game" ] || continue
    mkdir -p "$edition/mods"
    # a new file renamed over the old one, never a loaded library overwritten in place
    cp "$out/rearmed-mods.so" "$edition/mods/rearmed-mods.so.new"
    mv -f "$edition/mods/rearmed-mods.so.new" "$edition/mods/rearmed-mods.so"
    echo "installed: $edition/mods/rearmed-mods.so"
  done
fi
