#!/bin/sh
# Re-ARMed Mods as an AppImage, as the Mac has it as an app: one file that opens the mods' installer and settings
# (linux/gui) and carries the library it installs (build/linux/rearmed-mods.so, from linux/build.sh first). Song Stems'
# helper goes in too (linux/gui/stems: rs-stems, ONNX Runtime's library and notices, the model, Demucs' licence), which
# the app installs with the library. The model isn't in the repository: RS_STEMS_MODEL is its ONNX export
# (stems/convert/export_onnx.py), default build/stems/htdemucs_6s.onnx; without it the AppImage is built without the
# helper, with a warning.
#   linux/appimage.sh           -> build/linux/Re-ARMed_Mods-<version>-x86_64.AppImage
# Inside, the app and the library are laid out as in this repository (usr/share/rearmed-mods/linux/gui, the icon in
# gui/icon), so the app finds them as it does here. It uses the system's Python 3 with GTK 3, as RS Re-ARMed's
# installer does. appimagetool and the runtime it puts in front of the image are downloaded once into
# build/linux/appimagetool, each a fixed release checked against its SHA-256, and appimagetool (an AppImage itself) is
# run unpacked, as a build container has no FUSE. linux/container-build.sh builds both in a container of an older
# system, for an AppImage that runs on that system and everything newer.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
out=$here/build/linux
version=$(cat "$here/VERSION")
lib=$out/rearmed-mods.so
[ -f "$lib" ] || { echo "appimage: no $lib: run linux/build.sh first" >&2; exit 1; }

tools=$out/appimagetool
tool_url=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
tool_sha=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
runtime_url=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
runtime_sha=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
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
fetch "$tool_url" "$tool_sha" "$tools/appimagetool-x86_64.AppImage"
fetch "$runtime_url" "$runtime_sha" "$tools/runtime-x86_64"
chmod +x "$tools/appimagetool-x86_64.AppImage"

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
model=${RS_STEMS_MODEL:-$here/build/stems/htdemucs_6s.onnx}
if [ -f "$model" ]; then
  "$here/stems/build.sh"
  stems=$share/linux/gui/stems
  mkdir -p "$stems"
  install -m 755 "$here/build/stems/rs-stems" "$here/stems/gpu.sh" "$stems/"
  install -m 644 "$here/build/stems/libonnxruntime.so.1" "$here/build/stems/LICENSE-onnxruntime" \
    "$here/build/stems/ThirdPartyNotices-onnxruntime.txt" "$here/stems/LICENSE-demucs" "$stems/"
  install -m 644 "$model" "$stems/htdemucs_6s.onnx"
else
  echo "warning: no Song Stems model at $model (RS_STEMS_MODEL): the AppImage is built without rs-stems" >&2
fi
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

image=$out/Re-ARMed_Mods-$version-x86_64.AppImage
rm -f "$image"
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$tools/appimagetool-x86_64.AppImage" --no-appstream \
  --runtime-file "$tools/runtime-x86_64" "$app" "$image"
echo "made $image ($(du -h "$image" | cut -f1))"
