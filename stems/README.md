# rs-stems

Takes the guitar or the bass out of the song you play. It is an add-on to the Song Stems mod
([`src/mod_song_stems.c`](../src/mod_song_stems.c), `SongStems = on` in `RSMods.ini`), in both editions.

Two pieces:

- **The mod**, in the game. When a song is chosen it hands its audio to the helper. While the song plays, it mixes each
  block the game decodes with the helper's version of the song without the part, at the level you set (a line of the
  volume mod: 0% takes the part out, 100% is the song as it is). It reaches the game's decoded audio through RS
  Re-ARMed's hook point `ak_src_submit` (RS Re-ARMed 1.12 and later).
- **The helper**, `rs-stems`, a separate process. It decodes the song's Wwise Vorbis audio, separates it with Demucs
  (htdemucs_6s) and keeps the result in a cache of a fixed size. On a Mac the model is converted to Core ML and runs on
  the Neural Engine, never the GPU; on Linux (x86-64) it is exported to ONNX and runs in ONNX Runtime on the CPU, or on
  an NVIDIA GPU where the helper has ONNX Runtime's GPU package, or through Vulkan on another GPU, one the game doesn't
  draw with, where it has ONNX Runtime's WebGPU plugin.

## Folders

| | |
|---|---|
| `~/Library/Application Support/RS Re-ARMed/stems/` | the helper: `rs-stems` and the compiled model `htdemucs_6s.mlmodelc` (both editions use it) |
| `~/Library/Caches/RS Re-ARMed/stems/` | the cache: `<file id>.<part>.m4a`, `index.tsv`, `codebooks.bin`, `rs-stems.log`, `rs-stems.lock`, the FIFO `commands`, and `work/` |
| Linux: `stems/` in RS Re-ARMed's folder (`$RS_NATIVE_HOME`, else `~/.local/share/rs-rearmed`) | the helper: `rs-stems`, ONNX Runtime's `libonnxruntime.so.1` and the model `htdemucs_6s.onnx`; for a GPU, `gpu/` |
| Linux: `~/.cache/rs-rearmed/stems/` (in `$XDG_CACHE_HOME` if set) | the cache, as the Mac's, with `<file id>.<part>.opus` |

`RS_STEMS_HOME` and `RS_STEMS_CACHE` override the two.

## The mod and the helper

The game starts the helper (`rs-stems serve`) when `SongStems` is on and the helper is installed: with the network
guard, if the game has it, and none of the game's open files. On Linux the game's guard is part of the game's program
and doesn't go to the helper, which has its own from its start: a seccomp filter under which a socket other than a Unix
one, and io_uring, fail (`stems_linux.c`). Nor do Vulkan's layers for a window or its frames: MangoHud's (which the
game's Performance overlay turns on with `MANGOHUD=1`), Steam's overlay, OBS's capture, vkBasalt, gamescope's and the
low-latency layer, and Steam's recorder of pipelines are left out of the helper's environment and turned off by their
switches (`DISABLE_MANGOHUD=1` and the like: [`src/stems_env.h`](../src/stems_env.h)), and nothing in it names a layer
to load (`VK_INSTANCE_LAYERS`, `VK_LOADER_LAYERS_ENABLE`: a layer named in the first is loaded with its switch set all
the same, and one that isn't implicit has no switch). The helper does the same to its own environment as it starts,
however it was started. In the helper MangoHud's crashed it as it ended. A helper that doesn't come is started three
times, 30 s apart; one that came and has ended (the helper ends when `SongStems` is turned off) is started again. The
mod writes commands to the FIFO `commands`, one a line, fields separated by a tab; the helper answers through files.

| Line | |
|---|---|
| (empty) | once a second while the game runs; the helper ends 10 s after the last one, so also after a crash |
| `separate <wem> <file id> <part> <song key>` | make the song without `<part>` (`guitar` or `bass`) from the `.wem` file at path `<wem>` |
| `budget <MB>` | the cache's size (`SongStemsCacheMB`, default 500) |

The helper makes the FIFO when it starts and keeps it open for reading, so the mod's `open` fails until a helper is
there. Any line counts as a heartbeat. One helper runs at a time: a second one waits until the first has ended. A
`separate` for the song and part already under way is ignored.

The mod writes the song's `.wem` to `work/<file id>.wem` (it reads it from the song's archive) and the game's Vorbis
codebook library to `codebooks.bin` once (read from the game by name, `ak_vorbis_codebooks`: nothing of the game is in
this repository).

`codebooks.bin`: `"RSCB"`, u32 count, then count u32 offsets of each codebook from the start of the data, then the data.
The game's table has only where each codebook starts; the last one ends where the data ends.

For each `separate`, the helper writes `work/<file id>.<part>.pcm`, the song without the part, from its start, and the
mod reads it while the helper writes it:

| Offset | |
|---|---|
| 0 | `"RSSTEMS1"` |
| 8 | u32 file ID |
| 12 | u32 part: 0 guitar, 1 bass |
| 16 | u32 sample rate (the song's own) |
| 20 | u32 channels (the song's: 2, or 1 for a mono song) |
| 24 | u32 total frames (the song's, as the game decodes it) |
| 28 | u32 state: 0 working, 1 done, 2 failed |
| 32 | u32 ready frames: every frame before it is written; it only grows (atomic, written after the frames) |
| 64 | int16 interleaved, total frames × channels |

The samples are the song as the game's decoder makes it 16-bit (× 32767, truncated, as vgmstream does it), less the
part (× 32768), rounded and clipped.

The mod maps the file into the game's memory, so it must never be shorter than the mapping: the helper gives the file
its full size (64 bytes + total frames × channels × 2) before it sets the state or any ready frames, and never truncates
or rewrites a `.pcm` in place. A new one is made under a temporary name (`.pcm.new`) at its full size and with its
header, then renamed over the old one, which removes the old one in the same step; the mod sees the new file by its
inode and maps it again, while a mapping of the old one stays readable.

Frame N of the file is frame N of the song as the game's decoder gives it (the hook's position), so the mod mixes a
block at its position without searching. A song in the cache is decoded from its `.m4a` (Linux: `.opus`) into the same
file, ready at once (a copy that ends before the song does leaves the ready frames where it ends, and the state failed).
A new `separate` stops the one under way; the helper keeps one `.pcm` (the mod may still have the last one mapped: the
helper removes it, and a mapped file stays readable), and removes any left in `work/` when it starts. The `.wem` files
are the mod's: the helper only reads them.

The cache keeps the song without the part (the backing), not the part: lossy coding hides its noise under what it codes,
and the backing hides its own. It is AAC at 256 kbps (128 kbps mono), stored once the separation is done. On Linux it is
Opus at the same rates, with the system's `libopus.so.0` (loaded when it is needed: without it, nothing is cached), in a
file of the helper's own: `"RSOPUS1\0"`, u32 the song's rate, channels and frames, u32 the frames at 48 kHz, u32 the
encoder's lookahead (the samples the decoder gives before the song's), u32 0, then each 20 ms packet as a u16 length
and its bytes. Opus is 48 kHz: a song at another rate is resampled for it and back. Each `separate` counts as a play
(`index.tsv`, a line an entry, tab-separated: file ID, part (`guitar` or `bass`), bytes, plays, last played in Unix
seconds). The budget counts the cached files, in MB of 1,000,000 bytes. Over the budget, the
entry with the lowest score goes first: its plays, halved for every 30 days since it was last played. The song being
played (the last `separate`'s, both parts) is never removed.

## Build and install

The helper runs on macOS 15 or later on Apple silicon (the model is converted for macOS 15), and needs only the Xcode
tools to build: Foundation, Core ML, Accelerate and AudioToolbox.

On Linux (x86-64) it needs a C compiler. `build.sh` fetches ONNX Runtime's release for Linux (a fixed version, checked
against its SHA-256) into the build folder once, and puts its `libonnxruntime.so.1` beside the helper, which opens it
there (it isn't linked to it). At run time it needs the C library it was built with or a newer one (ONNX Runtime asks for glibc 2.28; the
packaged helper is built with the library, in `linux/container-build.sh`'s older system) and, for the cache,
`libopus.so.0`, which a desktop has.

```bash
stems/build.sh            # build/stems/rs-stems
stems/install.sh          # the helper and the model into RS Re-ARMed/stems, and the model compiled once (20-50 s)
stems/test.sh             # the tests: decoding, separation, the protocol (each skipped without its files)
```

The model isn't in the repository: [`convert/`](convert/README.md) makes it, and `install.sh` takes it from
`RS_STEMS_MODEL` (default `build/stems/htdemucs_6s.mlpackage`; on Linux `build/stems/htdemucs_6s.onnx`, which
`convert/export_onnx.py` makes). The app's release build (`gui/build-app.sh`) takes it the
same way and carries the helper, the model compiled and [Demucs' licence](LICENSE-demucs) in
`Contents/Resources/stems`; the app installs them with the mods on macOS 15 and later and starts `rs-stems warm`. The first load of a model compiles it for the Neural
Engine; `install.sh` does it, so a song doesn't wait for it.

By hand, `rs-stems separate <wem> <file id> <part> <out.pcm>` separates one song without the cache and prints how long
it took, `rs-stems decode <wem> <out.wav>` writes the song as the helper decodes it, and `rs-stems warm` loads the model.
`RS_STEMS_OVERLAP` (default 0.25) is how much the 7.8 s segments overlap: less is faster, more is smoother. The tests'
`codebooks.bin` comes from the Mac game's binary (`tools/codebooks_from_mac.py`); like everything of the game, keep it
out of the repository.

## How it works

The `.wem` is Wwise's Vorbis: the setup header names its codebooks by number in the game's library, and its packets leave
out the bits a standard Vorbis packet starts with. `wwise_vorbis.c` decodes it directly (written from the Vorbis I
specification, doing what libvorbis does where the specification leaves room), to within 1 LSB of vgmstream, the same
length and the same frames. A `.wem` comes from a song's archive, so from anybody: a header whose offsets are past the
data, whose sample rate is outside 8 to 192 kHz, or that names more frames than its packets can hold (three bytes a
packet at least, half a long block a packet at most) or than 2^28, and a setup header that ends early, are refused with
a line in `rs-stems.log`, and the song plays as it is.

The separation is demucs' own, `apply_model` with `shifts=0`: the song normalised by its mono mix, 7.8 s segments cut
and cross-faded as demucs does, the spectrogram and the normalisations of each segment (`stems_dsp.c`) on the CPU with
Accelerate, the network on the Neural Engine (compute units CPU and Neural Engine, which puts all of it there). While the
Neural Engine runs one segment, the CPU prepares the next and finishes the one before, at utility priority. A song at
another rate than 44.1 kHz is resampled for the model and back. Frames are ready once no later segment changes them.

On Linux the platform's parts are `stems_linux.c`'s, and the rest is the same code: `stems_dsp.c`'s plain loops and FFT
in place of Accelerate's (`wwise_vorbis.c`'s DCT too), within rounding of them. The network runs in ONNX Runtime on the
CPU, fp32, on a third of the CPUs (1 to 4 threads; `RS_STEMS_THREADS` sets it), at the lowest priority there is
(`SCHED_IDLE`), so the game's threads always go first. That priority doesn't keep a helper thread off the rest of a
core whose other hyperthread the game's sound is on, which made the whole sound drop out every few seconds; so while
it separates, the helper keeps to whole cores of its own (one cache group of two or more, else the upper half of the
cores) and moves the game's real-time threads to the others, and gives them their CPUs back when it is done
(`RS_STEMS_APART=0`: no split). ONNX Runtime's own telemetry, on by default (Microsoft's: a
device ID and a queue of events under `~/.cache/Microsoft`, sent over HTTPS), is turned off before it loads
(`ORT_DISABLE_TELEMETRY`), and the network guard would stop any sending. A segment takes about 3 s on a 6-core, 35 W
desktop CPU of 2020 (4 threads): a song of 4 minutes in a little over 2 minutes, its first 30 s ready in about 20 s.
While the game plays, on half of that CPU, it goes about as fast as the song (a song of 6 minutes in 6.5), so there a
song's first play is mostly as it is, and the next ones come from the cache. Until then the song plays as it is. While it separates a song of 6 minutes the helper holds 2.2 to 3 GB of memory, most
of it the network's working memory; between songs, with the model loaded, about 400 MB. The song without the guitar
comes out 59 dB from demucs' own (`apply_model` in PyTorch).

With an NVIDIA GPU it can separate there instead, once `gpu.sh` (beside the helper) has set it up: the settings app's
**Set Up GPU**, **Download NVIDIA's Copies** and **Remove** in Song Stems' settings run it, or a terminal does. CUDA 13
suits a card of compute capability 7.5 or later (RTX 20, GTX 16 and later) with a driver of 580 or later, CUDA 12 a card
from 6.0 (GTX 10) with a driver of 525 or later. `sh gpu.sh` uses the system's CUDA 13 (or 12.8 or later) and cuDNN 9,
from the distribution (`sudo pacman -S cuda cudnn` on Arch), as the library loader finds them, and downloads only ONNX
Runtime's GPU package (about 250 MB for CUDA 13, 470 MB for 12); without them it lists what it found, says how to
install them, and stops. `sh gpu.sh --download` downloads NVIDIA's own copies too, with nothing installed on the system:
about 1.3 GB (1.9 GB on disk) for CUDA 13, 1.9 GB (2.7 GB) for 12. `--cuda 12` or `13` picks the CUDA, and `--remove`
takes it all away. Every download is pinned to its SHA-256, and at the end the model is loaded on the GPU once: a GPU
that won't take it leaves nothing behind. The settings app's update of the helper keeps `gpu/`.

ONNX Runtime's GPU package goes in `gpu/` beside the helper (its `libonnxruntime.so.1`,
`libonnxruntime_providers_shared.so` and `libonnxruntime_providers_cuda.so`, of the helper's own version of ONNX
Runtime, for CUDA 12 or 13), and with `--download` NVIDIA's CUDA runtime, cuBLAS, cuRAND, cuDNN 9 and NVRTC go in
`gpu/nvidia/` (NVIDIA's own packages of them, on PyPI). The helper opens those before ONNX Runtime's CUDA provider,
which then finds them by name; without `gpu/nvidia/` the provider finds the system's through the library loader. It
opens ONNX Runtime from `gpu/` when that's there, else its own. As the model loads it runs a segment of silence on the
GPU, so what the GPU can't do (a library missing or too old, too little of its memory) shows then, in the log, and the
helper uses the CPU; a GPU that fails in the middle of a song hands the rest to the CPU too. The log says where the
model runs. On the GPU the helper leaves the CPUs alone (no split), and `RS_STEMS_GPU=0` keeps it on the CPU. On an
RTX 2080 Ti, with CUDA 13, a song of 6 minutes takes 10 s (its first 30 s in 2.5 s) and 16 s of CPU time, 2.9 GB of
the GPU's memory, which the helper keeps while it runs, and comes out 81 dB from the CPU's, with NVIDIA's downloaded
libraries and with Arch's CUDA 13.5 and cuDNN 9.29 alike. ONNX Runtime 1.32's CUDA 12 build needs CUDA 12.8 or later:
12.6 lacks functions it calls.

Without an NVIDIA GPU, `sh gpu.sh` sets up another, AMD's or Intel's, for Vulkan (`sh gpu.sh --vulkan` whatever the
GPU): it downloads ONNX Runtime's WebGPU plugin (`libonnxruntime_providers_webgpu.so`, from its package on PyPI,
`onnxruntime-ep-webgpu` 0.6.0, 7 MB, pinned to its SHA-256) into `gpu/`, where the helper registers it with its own ONNX
Runtime, and the plugin's Dawn runs the network on the system's Vulkan (`libvulkan.so.1` and the GPU's driver for it,
Mesa's RADV or ANV); without Vulkan it says what to install. But not on a GPU built into the processor that the game
draws with: the network's work reaches the GPU in pieces of tens of milliseconds each there, and the game's frames wait
behind them. With the game on a Ryzen 5 PRO 4650GE's Radeon graphics, its main menu went from 60 frames a second to 4.6
while a song separated there, and to 17 with the work handed over a piece at a time (the plugin's
`maxNumPendingDispatches`), against 58.6 with the song on the CPU. A graphics card does each piece many times faster
(with the game on an RTX 2080 Ti, songs separated there through CUDA with no slowdown seen in play), so while the game
runs, the helper takes a card the game doesn't draw with, else the card it draws with, else a GPU built into the
processor where the game draws with another. It reads the game's open files in `/proc` (the helper's parent's, or
`RS_STEMS_GAME_PID`'s for a test): the DRM devices it has done work on (their `fdinfo`) and NVIDIA's `/dev/nvidiaN`,
each with its PCI address, which it matches to Vulkan's GPUs (`VK_EXT_pci_bus_info`). A card goes before a GPU built
into the processor, and a software one (llvmpipe, 13 times slower than the CPU) is never taken. Where the game draws
with the only GPU and it is built into the processor, or the game's files can't be read, the helper separates on the
CPU, and says why in the log; `RS_STEMS_GPU=shared` takes that GPU all the same. Dawn takes a GPU by its place in its own list, which the helper
works out the same way (the plugin's `adapterIndex`, with Mesa's device-select layer off so that both see one order),
and after the first segment the kernel's count of the helper's own work on each GPU shows that it went to the one meant,
else the CPU (where the kernel counts it: amdgpu's, i915's and xe's, from Linux 5.19). `gpu.sh` loads the model as the
helper would with the game on each GPU in turn (`RS_STEMS_GAME_PCI`, the PCI addresses the helper takes for the game's),
says where it went each time, and keeps `gpu/` where any of them was a GPU. Where none was, but the model loads on a GPU
without the game, that GPU is built into the processor and the game's: it says so, removes `gpu/` again, and names
`RS_STEMS_GPU=shared`. A GPU the kernel has but Vulkan doesn't list it names, with what Vulkan needs for it: the GPU's
Vulkan driver, and for an older card of AMD's (GCN 1 or 2, such as an R9 390) the `amdgpu` kernel driver, as `radeon`
has no Vulkan. Where the driver is there but didn't load, it says why, as Vulkan's loader gave it
(`VK_LOADER_DEBUG=error` for the helper's check): beside an R9 390, Mesa's driver needed a `libLLVM.so.23.1` that the
system hadn't got. Stopped while the model loads, it puts the setup before it back. The settings app offers
**Set Up GPU** for Vulkan where the system has a GPU and none of NVIDIA's (`linux/gui/gpu.py` lists them in
`/sys/class/drm`, as `gpu.sh` does), and shows what `gpu.sh` said after it.

On that 4650GE without the game, a song of 3:30 separates in 181 s on its GPU against 207 s on its CPU (4 threads),
with 37 s of CPU time against 692 s, and 1.25 GB of memory against 3.2 GB (and about 3.1 GB of the GPU's, which on
this processor is the system's); it comes out 84 dB from the CPU's. A GPU built into a processor may be little faster
than the CPU beside it. Not yet tried: a card of AMD's or Intel's, with the game on it or on another GPU.
