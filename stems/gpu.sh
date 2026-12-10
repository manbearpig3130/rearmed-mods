#!/bin/sh
# gpu.sh: Song Stems' helper on a GPU (Linux): an NVIDIA GPU through CUDA, another (AMD's, Intel's) through Vulkan.
#
# NVIDIA: the helper needs ONNX Runtime's GPU package, which this downloads (Microsoft's release on GitHub, checked
# against its SHA-256) into gpu/ in the helper's folder, and CUDA and cuDNN 9:
#
#   the system's, by default: CUDA 13, or 12.8 or later, and cuDNN 9, installed from the distribution (on Arch,
#   sudo pacman -S cuda cudnn) where the library loader finds them. About 250 MB to download for CUDA 13, 470 MB for 12.
#   Without them this says what is missing, how to install them, and stops.
#
#   or, with --download, NVIDIA's own copies of the CUDA runtime, cuBLAS, cuRAND, cuDNN and NVRTC (NVIDIA's packages on
#   PyPI, under NVIDIA's licences, each checked against its SHA-256) in gpu/nvidia/, which the helper takes before the
#   system's: nothing is installed on the system. About 1.3 GB to download for CUDA 13 (1.9 GB on disk), 1.9 GB for 12
#   (2.7 GB on disk).
#
# CUDA 13 is for a card of compute capability 7.5 or later (RTX 20, GTX 16 and later) with a driver of 580 or later;
# CUDA 12 for an older card from 6.0 (GTX 10), or a driver from 525. It needs the NVIDIA driver.
#
# Another GPU, or any with --vulkan: ONNX Runtime's WebGPU plugin (its package on PyPI, onnxruntime-ep-webgpu, 7 MB,
# checked against its SHA-256) in gpu/, which runs the helper's own ONNX Runtime on the GPU through the system's Vulkan
# (libvulkan.so.1 and the GPU's driver for it, which a desktop has for Steam's games). While the game runs, the helper
# uses a card, one the game doesn't draw with first, or a GPU built into the processor where the game draws with
# another; never the GPU built in that the game draws with, as its frames wait behind the separation there (a main
# menu at 60 frames a second went to 5), unless RS_STEMS_GPU=shared is set (stems_linux.c). It loads the model with
# the game on each GPU in turn, and keeps gpu/ where any of them took it.
#
# Either needs no root, and writes nowhere but gpu/.
#
#   sh gpu.sh                  set it up: CUDA with the system's CUDA for an NVIDIA GPU, else Vulkan (or again)
#   sh gpu.sh --download       NVIDIA: set it up with NVIDIA's own copies, downloaded
#   sh gpu.sh --cuda 12        NVIDIA: CUDA 12 (or 13) whatever the card, with either
#   sh gpu.sh --vulkan         through Vulkan, whatever the GPU (an NVIDIA card too)
#   sh gpu.sh --remove         take it away: the helper separates on the CPU
#
# The helper takes it up the next time the game starts it: start the game again, or turn Song Stems off and on. At the
# end the model is loaded on the GPU once; a GPU that won't take it leaves nothing behind.
#
# It ends with 0 when it is set up, 3 when the system's CUDA and cuDNN won't do and --download may (the settings app
# offers it then), 1 for anything else, 2 for a wrong option. The settings app's Set Up GPU runs it too
# (linux/gui/gpu.py), with RS_STEMS_APP=1: what it says to do next then names the app's buttons, not commands.
#
# ONNX Runtime's version here is the helper's own (build.sh): a helper of another version leaves gpu/ unused. The
# WebGPU plugin asks for ONNX Runtime 1.24.4 or later.
set -u
ort=1.32.0
webgpu=0.6.0
webgpu_sha=791d991f2779ae23cdd273d4689413e798080cfa4b736012ec53da8cd14a7c79
webgpu_url=https://files.pythonhosted.org/packages/98/57/656e7b4071d754674fc9f749bcd9dc0229efc685b084ca71932a34d7cad4/onnxruntime_ep_webgpu-0.6.0-py3-none-manylinux_2_28_x86_64.whl
cuda=""
remove=0
download=0
vulkan=0
while [ $# -gt 0 ]; do
  case $1 in
    --cuda) cuda=${2:-}; shift ;;
    --download) download=1 ;;
    --vulkan) vulkan=1 ;;
    --remove) remove=1 ;;
    *) echo "usage: sh gpu.sh [--download] [--cuda 12|13] [--vulkan] [--remove]" >&2; exit 2 ;;
  esac
  shift
done
if [ "$vulkan" = 1 ] && { [ "$download" = 1 ] || [ -n "$cuda" ]; }; then
  echo "--download and --cuda are for CUDA, not --vulkan." >&2
  exit 2
fi

# What to do next, as the settings app's buttons or as commands
if [ -n "${RS_STEMS_APP:-}" ]; then
  say_again="Set Up GPU again" say_download="Download NVIDIA's Copies" say_remove="Remove"
else
  say_again="run this again" say_download="sh $0 --download" say_remove="sh $0 --remove"
fi

# The helper's folder: this script's, where the app installed it with the helper; else as install.sh puts it
here=$(cd "$(dirname "$0")" && pwd)
if [ -x "$here/rs-stems" ]; then
  home=$here
elif [ -n "${RS_STEMS_HOME:-}" ]; then
  home=$RS_STEMS_HOME
elif [ -n "${RS_NATIVE_HOME:-}" ]; then
  home=$RS_NATIVE_HOME/stems
else
  home=${XDG_DATA_HOME:-$HOME/.local/share}/rs-rearmed/stems
fi
if [ ! -x "$home/rs-stems" ]; then
  echo "No Song Stems helper in $home: install Re-ARMed Mods first (or set RS_STEMS_HOME)." >&2
  exit 1
fi
gpu=$home/gpu
new=$home/gpu.new
if [ "$remove" = 1 ]; then
  rm -rf "$gpu" "$new"
  echo "Removed $gpu: Song Stems separates on the CPU from the next time the game starts its helper."
  exit 0
fi

# --- What both ways use ----------------------------------------------------------------------------------------------
fail() {
  echo "$*" >&2
  rm -rf "$new"
  exit 1
}

# fetch <url> <file> <sha256>: downloaded, and checked
fetch() {
  echo "  $(basename "$2")"
  curl -fL --retry 3 --progress-bar -o "$2" "$1" || fail "Can't download $1."
  echo "$3  $2" | sha256sum -c --quiet - || fail "$(basename "$2") isn't what was pinned (its SHA-256 differs)."
}

# unzip_to <wheel> <folder>, with whatever the system has to unpack a zip
unzip_to() {
  if command -v python3 >/dev/null; then
    python3 -I -m zipfile -e "$1" "$2"
  elif command -v unzip >/dev/null; then
    unzip -q "$1" -d "$2"
  elif command -v bsdtar >/dev/null; then
    bsdtar -xf "$1" -C "$2"
  else
    echo "Needs python3, unzip or bsdtar to unpack it." >&2
    return 1
  fi
}

# room <KB>: that much free in the helper's folder, or it says so and ends
room() {
  free=$(df -Pk "$home" | awk 'NR == 2 { print $4 }')
  if [ "${free:-0}" -lt "$1" ]; then
    if [ "$1" -lt 1000000 ]; then
      echo "$((($1 + 999) / 1000)) MB free are needed in $home; there are $((${free:-0} / 1000))." >&2
    else
      echo "$((($1 + 999999) / 1000000)) GB free are needed in $home; there are $((${free:-0} / 1000000))." >&2
    fi
    exit 1
  fi
}

# put_in_place: gpu.new becomes gpu/, with the old one aside (gpu.old) until the new one has loaded the model (keep,
# drop); stopped before then (the settings app's Stop, or Ctrl-C), the old one is put back
put_in_place() {
  rm -rf "$new/dl" "$gpu.old"
  [ -d "$gpu" ] && mv "$gpu" "$gpu.old"
  mv "$new" "$gpu" || fail "Can't put it in $gpu."
  trap 'rm -rf "$gpu"; [ -d "$gpu.old" ] && mv "$gpu.old" "$gpu"; exit 1' HUP INT TERM
}
keep() {
  trap - HUP INT TERM
  rm -rf "$gpu.old"
}
drop() {  # (the old one too: it is the new one that was asked for)
  trap - HUP INT TERM
  rm -rf "$gpu" "$gpu.old"
}

ldc=$(command -v ldconfig || echo /sbin/ldconfig)
osr=${RS_STEMS_OS_RELEASE:-/etc/os-release}  # what the system is (RS_STEMS_OS_RELEASE: another os-release, for tests)
sys_lib() { "$ldc" -p 2>/dev/null | awk -v l="$1" '$1 == l && /x86-64/ { print $NF; exit }'; }

# warm [PCI...]: the model loaded and a segment run, as the helper does (with the game drawing on the GPU at that
# PCI address, where one is given): 0 where it was on the GPU, else 1; what it said in $said, where in $where, the
# PCI addresses of the GPUs Vulkan has in $vulkan_has, where it said them, and in $vulkan_failed the Vulkan drivers
# that didn't load, each a line "library|library it needs and hasn't got|why", where the loader said why just before
vulkan_has=""
vulkan_failed=""
warm() {
  said=$(VK_LOADER_DEBUG=${VK_LOADER_DEBUG:+$VK_LOADER_DEBUG,}error RS_STEMS_HOME="$home" \
    RS_STEMS_GAME_PCI="${1:-}" "$home/rs-stems" warm 2>&1)
  vk=$(echo "$said" | sed -n "s/^rs-stems: Vulkan's GPUs://p" | tail -1)
  [ -n "$vk" ] && vulkan_has=$vk
  # the loader's errors (VK_LOADER_DEBUG=error): of a driver that doesn't load, the system's words (dlerror) and then
  # "loader_icd_scan: Failed loading library associated with ICD JSON <library>. Ignoring this JSON" ("Failed to add
  # ICD JSON <library>.  Skipping ICD JSON." before loader 1.3.211), each after "[Vulkan Loader] ERROR...: " from loader
  # 1.4.309 on, "ERROR...: " before it, or "ERROR: [Loader Message] Code 0 : " through a program's report of them; once
  # a driver (Dawn says it again, in words of its own). A 32-bit driver, which a 64-bit program never loads and loaders
  # before 1.3.211 name too, is no news.
  failed=$(echo "$said" | awk '
    /(Failed loading library associated with|Failed to add) ICD JSON / {
      lib = $0
      sub(/^.*(Failed loading library associated with|Failed to add) ICD JSON /, "", lib)
      sub(/\. +(Ignoring this|Skipping ICD) JSON.*$/, "", lib)
      why = prev
      prev = ""
      if (lib ~ /i386-linux-gnu|\/lib32\//) next
      sub(/^.*\[Loader Message\] Code -?[0-9]+ : /, "", why)
      sub(/^(\[Vulkan Loader\] )?ERROR[A-Z| ]*: */, "", why)
      need = ""
      if (match(why, /[^ :]+: cannot open shared object file/)) {
        need = substr(why, RSTART, RLENGTH)
        sub(/:.*$/, "", need)
      }
      if (!(lib in whys) || whys[lib] == "") { whys[lib] = why; needs[lib] = need }
      next
    }
    { prev = $0 ~ /^(\[Vulkan Loader\] )?ERROR|\[Loader Message\]/ ? $0 : "" }
    END { for (lib in whys) print lib "|" needs[lib] "|" whys[lib] }' | sort)
  [ -n "$failed" ] && vulkan_failed=$failed
  said=$(echo "$said" | grep -v -E -e "^rs-stems: Vulkan's GPUs:" -e "^(\[Vulkan Loader\] )?ERROR( \| [A-Z]+)*: ")
  where=$(echo "$said" | sed -n 's/^model loaded in [0-9.]* s, //p')
  case $where in "on the GPU"*) return 0 ;; esac
  return 1
}

# --- The card and its driver ------------------------------------------------------------------------------------------
smi=""
if [ "$vulkan" != 1 ]; then
  smi=$(nvidia-smi --query-gpu=name,driver_version,compute_cap --format=csv,noheader 2>/dev/null | head -1)
  old=$(nvidia-smi --query-gpu=name,driver_version --format=csv,noheader 2>/dev/null | head -1)
  case $smi in
    *", "*", "*) ;;
    *) if [ -n "$old" ]; then
         echo "$old: an NVIDIA GPU, whose driver doesn't give its compute capability, so it is older than CUDA" \
           "needs (525 or later). Update the driver, then $say_again; or, from a terminal, sh $0 --vulkan sets it" \
           "up through Vulkan instead." >&2
         exit 1
       fi ;;
  esac
fi
case $smi in
  *", "*", "*) ;;
  *)
    if [ "$download" = 1 ] || [ -n "$cuda" ]; then
      echo "No NVIDIA GPU with its driver found (nvidia-smi doesn't answer): --download and --cuda are for one." >&2
      exit 1
    fi
    # --- Another GPU, through Vulkan --------------------------------------------------------------------------------
    # the GPUs the kernel has (sysfs: each DRM card's PCI device, once), by maker (RS_STEMS_DRM: another folder, for
    # tests)
    drm=${RS_STEMS_DRM:-/sys/class/drm}
    maker() { case $1 in 0x1002) echo AMD ;; 0x8086) echo Intel ;; 0x10de) echo NVIDIA ;; *) echo "A GPU" ;; esac; }
    # the whole system updated, as the distribution has it: one of packages may be updated in part (partly=1); one
    # updated as a whole image, such as Fedora's atomic editions and Bazzite (rpm-ostree, then a restart) or SteamOS
    # (its settings), is not
    partly=1 update=""
    if grep -qs '^OSTREE_VERSION=' "$osr"; then partly=0 update=" (rpm-ostree upgrade, then restart)"
    elif grep -qsE '^ID=.*steamos' "$osr"; then partly=0
    elif grep -qsE '^(ID|ID_LIKE)=.*arch' "$osr"; then update=" (sudo pacman -Syu)"
    elif grep -qsE '^(ID|ID_LIKE)=.*(debian|ubuntu)' "$osr"; then
      update=" (sudo apt update, then sudo apt full-upgrade)"
    elif grep -qsE '^(ID|ID_LIKE)=.*(fedora|rhel)' "$osr"; then update=" (sudo dnf upgrade --refresh)"
    fi
    # why_not ADDRESS/VENDOR: why Vulkan doesn't list that GPU, where the loader said its driver (Mesa's, AMD's own or
    # NVK) didn't load; 1 where it said nothing of one. Of the maker's drivers that didn't load, one that misses another
    # library is the reason, before one that didn't load otherwise; one whose own file is missing is not (what is left
    # of a driver removed)
    why_not() {  # (its variables wn_*: sh has no others of a function's own)
      case ${1#*/} in 0x1002) wn_drv='radeon|amdvlk' ;; 0x8086) wn_drv='intel' ;; 0x10de) wn_drv='nouveau' ;;
        *) return 1 ;; esac
      wn_line=$(echo "$vulkan_failed" | grep -E "^[^|]*($wn_drv)[^|]*\|" | awk -F'|' '{
          lib = $1; need = $2; sub(/^.*\//, "", lib); sub(/^.*\//, "", need)
          rank = need == "" ? 1 : 0
          if (need != lib) print rank "|" $0 }' | sort | head -1)
      [ -n "$wn_line" ] || return 1
      wn_line=${wn_line#*|}
      wn_lib=${wn_line%%|*} wn_need=${wn_line#*|} wn_why=${wn_need#*|} wn_need=${wn_need%%|*}
      wn_what="  Vulkan doesn't list the $(maker "${1#*/}") GPU (${1%/*}): its driver, ${wn_lib##*/},"
      if [ -z "$wn_need" ]; then
        echo "$wn_what didn't load${wn_why:+ ($wn_why)}. Update the whole system$update, or install the driver" \
          "again, then $say_again."
      elif [ "$partly" = 1 ]; then
        echo "$wn_what is installed but can't load, as ${wn_need##*/} is missing. That usually means the system" \
          "was only partly updated: update all of it$update, then $say_again."
      else
        echo "$wn_what is installed but can't load, as ${wn_need##*/} is missing. Update the system$update, then" \
          "$say_again."
      fi
    }
    gpus=""
    devs=""  # each as address/vendor
    count=0
    for c in "$drm"/card[0-9] "$drm"/card[0-9][0-9]; do
      [ -e "$c/device/vendor" ] || continue
      dev=$(readlink -f "$c/device")
      case ${dev##*/} in virtio*) dev=${dev%/*} ;; esac  # (a virtual machine's GPU: its PCI device is the one above)
      dev=${dev##*/}
      case " $devs " in *" $dev/"*) continue ;; esac
      vendor=$(cat "$c/device/vendor")
      gpus="$gpus${gpus:+, }$(maker "$vendor") ($dev)"
      devs="$devs $dev/$vendor"
      count=$((count + 1))
    done
    if [ "$count" = 0 ]; then
      echo "No GPU found: Song Stems separates on the CPU." >&2
      exit 1
    fi
    echo "GPUs: $gpus"
    if [ -z "$(sys_lib libvulkan.so.1)" ]; then
      echo
      echo "Song Stems on the GPU needs Vulkan, which the system hasn't got (libvulkan.so.1). Install it from your"
      echo "distribution, with your GPU's driver for it, then $say_again:"
      if grep -qsE '^(ID|ID_LIKE)=.*arch' "$osr"; then
        echo "  sudo pacman -S vulkan-icd-loader vulkan-radeon     (AMD; vulkan-intel for Intel)"
      elif grep -qsE '^(ID|ID_LIKE)=.*(debian|ubuntu)' "$osr"; then
        echo "  sudo apt install libvulkan1 mesa-vulkan-drivers"
      elif grep -qsE '^(ID|ID_LIKE)=.*(fedora|rhel)' "$osr"; then
        echo "  sudo dnf install vulkan-loader mesa-vulkan-drivers"
      else
        echo "  the Vulkan loader (libvulkan.so.1) and Mesa's Vulkan drivers"
      fi
      exit 1
    fi
    room 100000
    echo "Downloading ONNX Runtime's WebGPU plugin $webgpu into $gpu:"
    rm -rf "$new"
    mkdir -p "$new/dl/x" || fail "Can't write in $home."
    fetch "$webgpu_url" "$new/dl/webgpu.whl" "$webgpu_sha"
    unzip_to "$new/dl/webgpu.whl" "$new/dl/x" || fail "Can't unpack the plugin's package."
    cp "$new/dl/x/onnxruntime_ep_webgpu/libonnxruntime_providers_webgpu.so" "$new/" || fail "The package has no plugin."
    lic=$(find "$new/dl/x" -path "*.dist-info/*" -name "LICENSE*" -type f | head -1)
    notes=$(find "$new/dl/x" -path "*.dist-info/*" -name "ThirdPartyNotices*" -type f | head -1)
    [ -n "$lic" ] && cp "$lic" "$new/LICENSE-onnxruntime-ep-webgpu.txt"
    [ -n "$notes" ] && cp "$notes" "$new/ThirdPartyNotices-onnxruntime-ep-webgpu.txt"
    echo "Vulkan: ONNX Runtime's WebGPU plugin $webgpu, with the system's Vulkan" >"$new/README.txt"
    put_in_place
    # as the helper chooses while the game runs: the game on each GPU in turn, and where the model goes then
    echo "Loading the model where the helper would separate, with the game on each GPU:"
    ok=0
    for d in $devs; do
      if warm "${d%/*}"; then ok=1; fi
      echo "  the game on $(maker "${d#*/}") (${d%/*}): ${where:-$said}"
    done
    # a GPU the kernel has and Vulkan hasn't (where Vulkan gives every GPU's address): nothing separates there. Only
    # AMD's, Intel's and NVIDIA's: another's (a server's display, a virtual machine's) has no driver to name
    case " $vulkan_has " in *" ? "* | "  ") ;; *)
      for d in $devs; do
        case ${d#*/} in 0x1002 | 0x8086 | 0x10de) ;; *) continue ;; esac
        case " $vulkan_has " in *" ${d%/*} "*) continue ;; esac
        why_not "$d" ||
          echo "  Vulkan doesn't list the $(maker "${d#*/}") GPU (${d%/*}), so Song Stems can't separate there. It" \
            "needs its Vulkan driver (Mesa's for AMD and Intel: on Arch vulkan-radeon or vulkan-intel), and an older" \
            "AMD card (GCN 1 or 2, such as an R9 390) the amdgpu kernel driver, which lspci -k names."
      done ;;
    esac
    if [ "$ok" = 1 ]; then
      keep
      echo "Done: Song Stems separates as above from the next time the game starts its helper (start the game" \
        "again, or turn Song Stems off and on). $say_remove takes it away."
      exit 0
    fi
    # never on a GPU: each is built into the processor, and the game's while it draws with it. Does the GPU take the
    # model at all, without the game?
    if warm; then
      drop
      echo "Not set up: the GPU takes the model, but it is built into the processor, and the game draws with it." \
        "Separating there would hold up the game's frames, so Song Stems separates on the CPU, and gpu/ is removed" \
        "again. To use it all the same, set RS_STEMS_GPU=shared for the game and for this."
      exit 1
    fi
    drop
    echo "The GPU didn't take the model, so gpu/ is removed again and Song Stems separates on the CPU:" >&2
    echo "$said" >&2
    case $said in
      *"Vulkan has no GPU"* | *"Vulkan doesn't start"*)
        told=0
        for d in $devs; do why_not "$d" >&2 && told=1; done
        if [ "$told" = 0 ]; then
          case $said in
            *"Vulkan has no GPU"*)
              echo "Vulkan has no driver for the GPU: install your distribution's Mesa Vulkan drivers (on Arch," \
                "vulkan-radeon or vulkan-intel), then $say_again." >&2 ;;
            *)
              echo "Vulkan doesn't start: its driver for the GPU is missing or doesn't load. Install your" \
                "distribution's Mesa Vulkan drivers (on Arch, vulkan-radeon or vulkan-intel), or, where they are" \
                "installed, update the whole system$update, then $say_again." >&2 ;;
          esac
        fi ;;
    esac
    exit 1 ;;
esac
name=$(echo "$smi" | awk -F', *' '{ print $1 }')
driver=$(echo "$smi" | awk -F', *' '{ split($2, v, "."); print v[1] + 0 }')
cap=$(echo "$smi" | awk -F', *' '{ split($3, v, "."); print v[1] * 10 + v[2] }')
echo "$name, driver $(echo "$smi" | awk -F', *' '{ print $2 }'), compute capability $(echo "$smi" | awk -F', *' '{ print $3 }')"
if [ "$cap" -lt 60 ]; then
  echo "This card is older than ONNX Runtime's GPU package is built for (compute capability 6.0, GTX 10, on):" \
    "Song Stems separates on the CPU." >&2
  exit 1
fi
if [ "$driver" -lt 525 ]; then
  echo "CUDA needs a driver of 525 or later: update the NVIDIA driver first." >&2
  exit 1
fi
ok13=0
[ "$cap" -ge 75 ] && [ "$driver" -ge 580 ] && ok13=1
case $cuda in
  "" | 12) ;;
  13) [ "$ok13" = 1 ] || { echo "CUDA 13 needs a card of compute capability 7.5 or later and a driver of 580 or later." >&2
        exit 1; } ;;
  *) echo "--cuda: 12 or 13" >&2; exit 2 ;;
esac
# the CUDA that suits the card, where nothing else decides
best=12
[ "$ok13" = 1 ] && best=13

# --- The system's CUDA and cuDNN, as the library loader finds them (as the helper will) ------------------------------
need() { echo "libcudart.so.$1 libcublas.so.$1 libcublasLt.so.$1 libcurand.so.10 libcudnn.so.9"; }
# the version of library $1 at $2, from the name of the file it leads to (libcudart.so.13.5.76: 13.5.76), if it has one
version() { r=$(basename "$(readlink -f "$2")"); case $r in "$1".*) echo "${r#"${1%.so.*}.so."}" ;; esac; }
has_set() {  # has_set 12|13: every library there, and CUDA 12 at 12.8 or later where its version shows
  for l in $(need "$1"); do [ -n "$(sys_lib "$l")" ] || return 1; done
  [ "$1" = 13 ] && return 0
  v=$(version libcudart.so.12 "$(sys_lib libcudart.so.12)")
  [ -z "$v" ] || [ "$(echo "$v" | cut -d. -f2)" -ge 8 ]
}
show_set() {  # each library of CUDA $1's set, where it is and its version
  for l in $(need "$1"); do
    p=$(sys_lib "$l")
    if [ -n "$p" ]; then v=$(version "$l" "$p"); echo "  $l: $p${v:+ ($v)}"; else echo "  $l: not found"; fi
  done
}

if [ "$download" = 0 ]; then
  if [ -z "$cuda" ]; then
    if [ "$ok13" = 1 ] && has_set 13; then cuda=13; elif has_set 12; then cuda=12; fi
  elif ! has_set "$cuda"; then
    best=$cuda
    cuda=""
  fi
  if [ -z "$cuda" ]; then
    echo
    echo "Song Stems on the GPU needs CUDA $best$([ "$best" = 12 ] && echo " (12.8 or later)") and cuDNN 9. The system has:"
    show_set "$best"
    echo
    echo "Either install them from your distribution, then $say_again:"
    if grep -qsE '^(ID|ID_LIKE)=.*arch' "$osr"; then
      echo "  sudo pacman -S cuda cudnn"
    else
      echo "  CUDA $best and cuDNN 9 for CUDA $best, from NVIDIA's repository for your distribution:"
      echo "  https://developer.nvidia.com/cuda-downloads and https://developer.nvidia.com/cudnn-downloads"
    fi
    if [ "$best" = 13 ]; then size="1.3 GB to download, 1.9 GB on disk"; else size="1.9 GB to download, 2.7 GB on disk"; fi
    echo "or have NVIDIA's own copies downloaded into Song Stems' folder, with nothing installed on the system"
    echo "($size):"
    echo "  $say_download"
    [ -e /run/ostree-booted ] &&
      echo "On an image-based system like this one, where packages are layered onto the image, that is the simpler."
    exit 3
  fi
  echo "The system's CUDA $cuda and cuDNN:"
  show_set "$cuda"
elif [ -z "$cuda" ]; then
  cuda=$best
fi

# --- What it downloads: ONNX Runtime's package; with --download, NVIDIA's (name, version, SHA-256, link) -------------
if [ "$cuda" = 13 ]; then
  ort_sha=f7f4bdaa2db5edd0652e9c205f2cba18317f74af3bf2fdeefa34b5af160f10f0
  room=1000000
  wheels="nvidia-cuda-runtime 13.5.76 9b23c3a1cfd00e47ab730c5f74c5ae75521feb803bf4e65b7870e8b6bbff5f13 https://files.pythonhosted.org/packages/88/50/3e587a53bc63b696945a9d40b61c30d4bf96d811883fd84f0b745a3981ce/nvidia_cuda_runtime-13.5.76-py3-none-manylinux2014_x86_64.manylinux_2_17_x86_64.whl
nvidia-cublas 13.11.0.59 f174229685d908a1c98313d1ac6c9acb7e5072d6c8c3830c237deb8ea3789ad8 https://files.pythonhosted.org/packages/04/00/2e4c5fea10635a4c722f5d6e6b854ab6846ece521c0f78c6fe873a84e937/nvidia_cublas-13.11.0.59-py3-none-manylinux1_x86_64.manylinux_2_5_x86_64.whl
nvidia-curand 10.4.5.76 7a1dc0a6779b2a2f16822b420f36b2c6b1e67efb9f498af913cd21a8acfda16b https://files.pythonhosted.org/packages/ba/87/2019ee052c035e2e7d41bfd2c9eee424972b547113d6f2583d5ffb52dd95/nvidia_curand-10.4.5.76-py3-none-manylinux_2_27_x86_64.whl
nvidia-cudnn-cu13 9.29.0.40 281e8733cf5fa4b43c062d39b4286a053567ac21f786de87a7c1794bd5e92c82 https://files.pythonhosted.org/packages/b7/93/026d80a7faa58a6df3e2fbefb68f8951362d62d91ef9a7f2cea3d586612f/nvidia_cudnn_cu13-9.29.0.40-py3-none-manylinux_2_27_x86_64.whl
nvidia-cuda-nvrtc 13.5.79 6aa9dc4ff34175ec50027965859672e10adeab03aecf8b1cf67ca37b2764b313 https://files.pythonhosted.org/packages/8e/1d/dcba3aded6bd4a14f9dea04e701681969a2fdfe59e8e5eeb3c5559dcc294/nvidia_cuda_nvrtc-13.5.79-py3-none-manylinux2010_x86_64.manylinux_2_12_x86_64.whl"
  [ "$download" = 1 ] && room=3500000
else
  ort_sha=78d4893569fb3a9ed61cb860a89241133c33e09b08d25043a1b6e72bd918099b
  room=1500000
  wheels="nvidia-cuda-runtime-cu12 12.9.79 25bba2dfb01d48a9b59ca474a1ac43c6ebf7011f1b0b8cc44f54eb6ac48a96c3 https://files.pythonhosted.org/packages/bc/46/a92db19b8309581092a3add7e6fceb4c301a3fd233969856a8cbf042cd3c/nvidia_cuda_runtime_cu12-12.9.79-py3-none-manylinux2014_x86_64.manylinux_2_17_x86_64.whl
nvidia-cublas-cu12 12.9.3.13 d7d51055f161b317c7105ddaae90e71eda059026074ffef93cf7cde2886bfe72 https://files.pythonhosted.org/packages/7b/ea/9b6c36aef90766eebb4763aded157039e797ae9789c9c216e960d1d3cd47/nvidia_cublas_cu12-12.9.3.13-py3-none-manylinux_2_27_x86_64.whl
nvidia-curand-cu12 10.3.10.19 49b274db4780d421bd2ccd362e1415c13887c53c214f0d4b761752b8f9f6aa1e https://files.pythonhosted.org/packages/31/44/193a0e171750ca9f8320626e8a1f2381e4077a65e69e2fb9708bd479e34a/nvidia_curand_cu12-10.3.10.19-py3-none-manylinux_2_27_x86_64.whl
nvidia-cudnn-cu12 9.29.0.40 d9b9184290e7f9997bcd7ccaef4e992f7f736e0717755bbd6002afac611e97aa https://files.pythonhosted.org/packages/b0/d4/61e0dbc4673928440c8be78293ae2eb8c485889d29e71b09cc3041934c59/nvidia_cudnn_cu12-9.29.0.40-py3-none-manylinux_2_27_x86_64.whl
nvidia-cuda-nvrtc-cu12 12.9.86 210cf05005a447e29214e9ce50851e83fc5f4358df8b453155d5e1918094dcb4 https://files.pythonhosted.org/packages/b8/85/e4af82cc9202023862090bfca4ea827d533329e925c758f0cde964cb54b7/nvidia_cuda_nvrtc_cu12-12.9.86-py3-none-manylinux2010_x86_64.manylinux_2_12_x86_64.whl"
  [ "$download" = 1 ] && room=4500000
fi
room "$room"
if [ "$download" = 1 ] && ! command -v python3 >/dev/null && ! command -v unzip >/dev/null &&
  ! command -v bsdtar >/dev/null; then
  echo "Needs python3, unzip or bsdtar to unpack NVIDIA's packages." >&2
  exit 1
fi

if [ "$download" = 1 ]; then
  echo "Downloading ONNX Runtime $ort's GPU package and NVIDIA's CUDA $cuda libraries into $gpu:"
else
  echo "Downloading ONNX Runtime $ort's GPU package for CUDA $cuda into $gpu:"
fi
rm -rf "$new"
mkdir -p "$new/dl" || fail "Can't write in $home."
pkg=onnxruntime-linux-x64-gpu_cuda$cuda-$ort
fetch "https://github.com/microsoft/onnxruntime/releases/download/v$ort/$pkg.tgz" "$new/dl/$pkg.tgz" "$ort_sha"
tar xzf "$new/dl/$pkg.tgz" -C "$new/dl" "$pkg/lib" "$pkg/LICENSE" "$pkg/ThirdPartyNotices.txt" || fail "Can't unpack $pkg.tgz."
for f in libonnxruntime.so.1 libonnxruntime_providers_shared.so libonnxruntime_providers_cuda.so; do
  cp -L "$new/dl/$pkg/lib/$f" "$new/" || fail "$pkg.tgz has no $f."
done
cp "$new/dl/$pkg/LICENSE" "$new/LICENSE-onnxruntime"
cp "$new/dl/$pkg/ThirdPartyNotices.txt" "$new/ThirdPartyNotices-onnxruntime.txt"
rm -rf "$new/dl/$pkg" "$new/dl/$pkg.tgz"
if [ "$download" = 1 ]; then
  mkdir "$new/nvidia" || fail "Can't write in $home."
  # each wheel's libraries (not NVBLAS, nor NVRTC's .alt builds), and its licence; the wheel gone before the next
  echo "$wheels" | while read -r pname version sha url; do
    w=$new/dl/$pname-$version.whl
    fetch "$url" "$w" "$sha"
    mkdir "$new/dl/x" && unzip_to "$w" "$new/dl/x" || fail "Can't unpack $(basename "$w")."
    find "$new/dl/x" -path "*/lib/*.so*" -type f ! -name "libnvblas*" ! -name "*.alt.*" -exec cp {} "$new/nvidia/" \;
    lic=$(find "$new/dl/x" -path "*.dist-info/*" -iname "LICENSE*" -type f | head -1)
    [ -n "$lic" ] && cp "$lic" "$new/nvidia/LICENSE-$pname.txt"
    rm -rf "$new/dl/x" "$w"
  done
  for l in $(need "$cuda"); do
    [ -f "$new/nvidia/$l" ] || fail "NVIDIA's libraries aren't all there (no $l): try again."
  done
  from="NVIDIA's copies in gpu/nvidia: $(echo "$wheels" | awk '{ printf "%s%s %s", (NR > 1 ? ", " : ""), $1, $2 }')"
else
  from="the system's CUDA and cuDNN"
fi
echo "CUDA $cuda: ONNX Runtime $ort, with $from" >"$new/README.txt"
put_in_place

# --- The model loaded on the GPU, and a segment run there, as the helper does ----------------------------------------
echo "Loading the model on the GPU:"
if warm; then
  keep
  echo "  $where"
  echo "Done: Song Stems separates on the GPU from the next time the game starts its helper (start the game again," \
    "or turn Song Stems off and on). $say_remove takes it away."
else
  drop
  echo "The GPU didn't take the model, so gpu/ is removed again and Song Stems separates on the CPU:" >&2
  echo "$said" >&2
  if [ "$download" = 0 ]; then
    echo "With NVIDIA's own copies of CUDA and cuDNN instead of the system's: $say_download" >&2
    exit 3
  fi
  exit 1
fi
