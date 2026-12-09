#!/bin/sh
# Builds rs-stems into $RS_BUILD_DIR/stems (default build/stems).
#
# macOS: needs only the Xcode tools. The helper runs on macOS 15 or later, the oldest the model is converted for (its
# attention op is macOS 15's).
#
# Linux (x86-64): needs a C compiler. ONNX Runtime's release for Linux is fetched once into the build folder (a fixed
# version, checked against its SHA-256; or put its .tgz there first), and its libonnxruntime.so.1 is put beside the
# helper, which finds it there, with its licence and third-party notices (MIT: they go wherever the library goes).
# libopus.so.0 is the system's, looked for at run time (stems_linux.c).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)
out=${RS_BUILD_DIR:-$root/build}/stems
mkdir -p "$out"

if [ "$(uname -s)" = Linux ]; then
  ort_version=1.32.0
  ort_sha256=bb169b7e374731730d2ae406fb39de7be4b315f413a9132efe896261c31bb503
  ort=$out/onnxruntime-linux-x64-$ort_version
  tgz=$ort.tgz
  if [ ! -f "$ort/lib/libonnxruntime.so.1" ]; then
    if [ ! -f "$tgz" ]; then
      curl -fsSL --retry 3 -o "$tgz.part" \
        "https://github.com/microsoft/onnxruntime/releases/download/v$ort_version/onnxruntime-linux-x64-$ort_version.tgz"
      mv "$tgz.part" "$tgz"
    fi
    if ! echo "$ort_sha256  $tgz" | sha256sum -c --quiet -; then
      echo "$tgz isn't ONNX Runtime $ort_version's release (its SHA-256 differs): removed" >&2
      rm -f "$tgz"
      exit 1
    fi
    tar xzf "$tgz" -C "$out"
  fi
  cc=${CC:-cc}
  flags="-O2 -Wall -std=gnu11 -Wno-format-truncation"  # gcc's warning for a path that could pass PATH_MAX
  $cc $flags -c "$here/wwise_vorbis.c" -o "$out/wwise_vorbis.o"
  $cc $flags -c "$here/stems_dsp.c" -o "$out/stems_dsp.o"
  $cc $flags -c "$here/rs_stems.c" -o "$out/rs_stems.o"
  $cc $flags -I"$ort/include" -c "$here/stems_linux.c" -o "$out/stems_linux.o"
  $cc "$out/rs_stems.o" "$out/stems_linux.o" "$out/wwise_vorbis.o" "$out/stems_dsp.o" -L"$ort/lib" -lonnxruntime \
    -ldl -lpthread -lm -Wl,-rpath,'$ORIGIN' -o "$out/rs-stems"
  cp -L "$ort/lib/libonnxruntime.so.1" "$out/libonnxruntime.so.1"
  cp "$ort/LICENSE" "$out/LICENSE-onnxruntime"
  cp "$ort/ThirdPartyNotices.txt" "$out/ThirdPartyNotices-onnxruntime.txt"
  echo "built: $out/rs-stems (with $out/libonnxruntime.so.1)"
  exit 0
fi

flags="-arch arm64 -O2 -Wall -mmacosx-version-min=15.0"
clang $flags -c "$here/wwise_vorbis.c" -o "$out/wwise_vorbis.o"
clang $flags -c "$here/stems_dsp.c" -o "$out/stems_dsp.o"
clang $flags -c "$here/rs_stems.c" -o "$out/rs_stems.o"
clang $flags -fobjc-arc -c "$here/stems_apple.m" -o "$out/stems_apple.o"
clang $flags "$out/rs_stems.o" "$out/stems_apple.o" "$out/wwise_vorbis.o" "$out/stems_dsp.o" -framework Foundation \
  -framework CoreML -framework Accelerate -framework AudioToolbox -o "$out/rs-stems"
codesign --force -s - "$out/rs-stems"
echo "built: $out/rs-stems"
