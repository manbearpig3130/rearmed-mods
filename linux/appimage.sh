#!/bin/sh
# Re-ARMed Mods as an AppImage, as the Mac has it as an app: one file that opens the mods' installer and settings
# (linux/gui) and carries the library it installs (build/linux/rearmed-mods.so, from linux/build.sh first).
#   linux/appimage.sh           -> build/linux/Re-ARMed_Mods-<version>-x86_64.AppImage (or -aarch64, of an arm64 library)
# Inside, the app and the library are laid out as in this repository (usr/share/rearmed-mods/linux/gui, the icon in
# gui/icon), so the app finds them as it does here. It uses the system's Python 3 with GTK 3, as RS Re-ARMed's
# installer does. appimagetool and the runtime it puts in front of the image are downloaded once into
# build/linux/appimagetool, each a fixed release checked against its SHA-256, and appimagetool (an AppImage itself) is
# run unpacked, as a build container has no FUSE. linux/container-build.sh builds both in a container of an older
# system, for an AppImage that runs on that system and everything newer. The AppImage is the library's machine's:
# x86-64's, or arm64's (for Learn & Play on arm64 Linux, the one edition RS Re-ARMed has there); the runtime is that
# machine's, appimagetool the build machine's.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
out=$here/build/linux
version=$(cat "$here/VERSION")
lib=$out/rearmed-mods.so
[ -f "$lib" ] || { echo "appimage: no $lib: run linux/build.sh first" >&2; exit 1; }
# The AppImage is the library's machine's, by its ELF header's (two bytes at 18, little-endian): EM_X86_64, 0x3e, or
# EM_AARCH64, 0xb7. A library for another is refused, not packed.
case $(od -An -tx1 -j18 -N2 "$lib" 2>/dev/null | tr -d ' \n') in
3e00) arch=x86_64 runtime_sha=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d ;;
b700) arch=aarch64 runtime_sha=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444 ;;
*) echo "appimage: $lib is not an x86-64 or arm64 library: build it on one, or with linux/container-build.sh" >&2; exit 1 ;;
esac
case $(uname -m) in
x86_64) tool=appimagetool-x86_64.AppImage tool_sha=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0 ;;
aarch64) tool=appimagetool-aarch64.AppImage tool_sha=f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158 ;;
*) echo "appimage: no appimagetool here for $(uname -m): x86_64 or aarch64" >&2; exit 1 ;;
esac

tools=$out/appimagetool
tool_url=https://github.com/AppImage/appimagetool/releases/download/1.9.1/$tool
runtime=runtime-$arch
runtime_url=https://github.com/AppImage/type2-runtime/releases/download/20251108/$runtime
fetch() {  # URL SHA256 FILE
  if [ ! -f "$3" ] || [ "$(sha256sum "$3" | cut -d' ' -f1)" != "$2" ]; then
    echo "downloading $1"
    curl -fL --retry 3 -o "$3.part" "$1"
    got=$(sha256sum "$3.part" | cut -d' ' -f1)
    [ "$got" = "$2" ] || { echo "appimage: $1 is not the file expected (SHA-256 $got)" >&2; rm -f "$3.part"; exit 1; }
    mv "$3.part" "$3"
  fi
}
mkdir -p "$tools"
fetch "$tool_url" "$tool_sha" "$tools/$tool"
fetch "$runtime_url" "$runtime_sha" "$tools/$runtime"
chmod +x "$tools/$tool"
run=$tools/$tool
if [ -n "${RSM_EMULATED:-}" ]; then
  # (a container emulated by qemu-user, linux/container-build.sh's: binfmt_misc gives qemu-user an ELF file by its
  # header, whose padding an AppImage marks as one, "AI\2" at byte 8; a copy without the mark is a plain ELF file to
  # it, and runs the same)
  run=$tools/$tool.emulated
  cp "$tools/$tool" "$run"
  printf '\0\0\0' | dd of="$run" bs=1 seek=8 conv=notrunc 2>/dev/null
fi

app=$out/AppDir
share=$app/usr/share/rearmed-mods
rm -rf "$app"
mkdir -p "$share/linux/gui" "$share/gui/icon"
for f in "$here"/linux/gui/*.py; do
  case "$(basename "$f")" in test_*) ;; *) install -m 644 "$f" "$share/linux/gui/" ;; esac
done
install -m 755 "$here/linux/gui/rearmed-mods" "$share/linux/gui/"
strip --strip-debug -o "$share/linux/gui/rearmed-mods.so" "$lib"
install -m 644 "$here/gui/icon/AppIcon.svg" "$share/gui/icon/"
install -m 644 "$here/LICENSE" "$here/linux/README.md" "$share/"
cat > "$app/AppRun" <<'END'
#!/bin/sh
exec "$(dirname "$(readlink -f "$0")")/usr/share/rearmed-mods/linux/gui/rearmed-mods" "$@"
END
chmod 755 "$app/AppRun"
cat > "$app/rearmed-mods.desktop" <<END
[Desktop Entry]
Type=Application
Name=Re-ARMed Mods
Comment=The mods of RS Re-ARMed: install them, switch them on, set their keys
Exec=rearmed-mods
Icon=rearmed-mods
Terminal=false
Categories=Game;Settings;
StartupWMClass=rearmed-mods
X-AppImage-Version=$version
END
cp "$here/gui/icon/AppIcon.svg" "$app/rearmed-mods.svg"
ln -s rearmed-mods.svg "$app/.DirIcon"

image=$out/Re-ARMed_Mods-$version-$arch.AppImage
rm -f "$image"
ARCH=$arch APPIMAGE_EXTRACT_AND_RUN=1 "$run" --no-appstream \
  --runtime-file "$tools/$runtime" "$app" "$image"
echo "made $image ($(du -h "$image" | cut -f1))"
