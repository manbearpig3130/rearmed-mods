#!/bin/sh
# The packaged Linux edition built in a container of an old system (linux/Containerfile), so that it runs on that
# system and on everything newer:
#   linux/container-build.sh         -> build/linux/rearmed-mods.so, build/linux/Re-ARMed_Mods-<version>-x86_64.AppImage
#   linux/container-build.sh --test  the same after ./test.sh in the container, on a virtual display (Xvfb) so that the
#                                    settings app's window is tested too, and fails if it can't be made
#                                    (RSM_WINDOW_TESTS=1; the workflows' way)
#   linux/container-build.sh aarch64 [--test]
#                                    the same for arm64, in an arm64 container: build/linux-aarch64/rearmed-mods.so,
#                                    build/linux-aarch64/Re-ARMed_Mods-<version>-aarch64.AppImage, for Learn & Play on
#                                    arm64 Linux (the one edition RS Re-ARMed has there)
# It needs podman 3.2 or newer or Docker 20.10 or newer (CONTAINER_ENGINE names another), and the network for the
# first run: the base image, its packages, and appimagetool (linux/appimage.sh, kept in build/linux/appimagetool from
# one run to the next). The source tree is the one this script is in, used as it is. At the end it says which C
# library the result asks for.
#
# For another machine's architecture (arm64 on an x86-64 PC) the engine runs the container emulated (qemu-user,
# registered with binfmt_misc: on Fedora the package qemu-user-static), more slowly; appimage.sh is told so
# (RSM_EMULATED=1), as qemu-user takes an AppImage's appimagetool only without its mark.
set -eu
test=0 arch=x86_64
for a in "$@"; do  # (in either order, as songbridge's container-build.sh takes them)
  case "$a" in
    --test) test=1 ;;
    x86_64|aarch64) arch=$a ;;
    *) echo "usage: $0 [x86_64|aarch64] [--test]" >&2; exit 2 ;;
  esac
done
root=$(cd "$(dirname "$0")/.." && pwd)
engine=${CONTAINER_ENGINE:-$(command -v podman >/dev/null 2>&1 && echo podman || echo docker)}
case $arch in
# An x86-64 container on any machine, as RS Re-ARMed's Linux edition and the AppImage are x86-64's (podman or Docker
# on an Apple Silicon Mac emulates it).
x86_64) image=rearmed-mods-linux-build platform=linux/amd64 out=build/linux ;;
# An arm64 one for arm64's, whose build/linux and build/tests are build/linux-aarch64 and build/tests-aarch64 here, so
# that the two builds are kept side by side
aarch64) image=rearmed-mods-linux-build-arm64 platform=linux/arm64 out=build/linux-aarch64 ;;
esac
host=$(uname -m)
[ "$host" != arm64 ] || host=aarch64  # (a Mac's name for it, whose engine's Linux is arm64)
emulated=
set --  # (the arguments are the folders mounted over the tree's: a path with spaces in it stays one word)
if [ "$arch" = aarch64 ]; then
  [ "$host" = aarch64 ] || emulated="-e RSM_EMULATED=1"
  mkdir -p "$root/build/linux-aarch64" "$root/build/tests-aarch64"
  set -- -v "$root/build/linux-aarch64":/src/build/linux -v "$root/build/tests-aarch64":/src/build/tests
fi
"$engine" build --platform $platform -t "$image" -f "$root/linux/Containerfile" "$root/linux"
# The files the build makes are the caller's. Where the container's root is the caller already (podman, rootless
# Docker), the tree is root's in the container and the build runs as root; where it is the real root (Docker), the
# tree is the caller's there, and the build runs as the caller.
# (label=disable: a system with SELinux lets the container read the tree without relabelling it)
owner=$("$engine" run --rm --platform $platform --security-opt label=disable -v "$root":/src "$image" stat -c %u /src)
as_caller=
[ "$owner" = 0 ] || as_caller="--user $(id -u):$(id -g) -e HOME=/tmp"
# Everything in build/linux is made again but appimagetool, which appimage.sh checks against its SHA-256.
"$engine" run --rm --platform $platform --security-opt label=disable $as_caller $emulated -v "$root":/src "$@" -w /src "$image" \
  sh -c '
    if [ "$1" = 1 ]; then RSM_WINDOW_TESTS=1 xvfb-run -a ./test.sh; fi &&
    { [ ! -d build/linux ] || find build/linux -mindepth 1 -maxdepth 1 ! -name appimagetool -exec rm -rf {} +; } &&
    linux/build.sh && linux/appimage.sh &&
    need=$(objdump -T build/linux/rearmed-mods.so | grep -o "GLIBC_[0-9.]*" | sort -uV | tail -1) &&
    echo "the library asks for $need at most; this system has $(ldd --version | head -1 | grep -o "[0-9.]*$")"' \
  sh "$test"
ls -l "$root/$out"/*.AppImage
