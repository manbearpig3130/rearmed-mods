#!/bin/sh
# The packaged Linux edition built in a container of an old system (linux/Containerfile), so that it runs on that
# system and on everything newer:
#   linux/container-build.sh    -> build/linux/rearmed-mods.so and build/linux/Re-ARMed_Mods-<version>-x86_64.AppImage
# It needs podman or docker (CONTAINER_ENGINE names another), and the network for the first run: the base image, its
# packages, and appimagetool (linux/appimage.sh). The source tree is the one this script is in, used as it is. At the
# end it says which C library the result asks for.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
engine=${CONTAINER_ENGINE:-$(command -v podman >/dev/null 2>&1 && echo podman || echo docker)}
image=rearmed-mods-linux-build
"$engine" build -t "$image" -f "$root/linux/Containerfile" "$root/linux"
# (label=disable: a system with SELinux lets the container read the tree without relabelling it)
"$engine" run --rm --security-opt label=disable -v "$root":/src -w /src "$image" sh -c '
    rm -rf build/linux && linux/build.sh && linux/appimage.sh &&
    need=$(objdump -T build/linux/rearmed-mods.so | grep -o "GLIBC_[0-9.]*" | sort -uV | tail -1) &&
    echo "the library asks for $need at most; this system has $(ldd --version | head -1 | grep -o "[0-9.]*$")"'
ls -l "$root"/build/linux/*.AppImage
