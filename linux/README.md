# rearmed-mods on Linux

RS Re-ARMed's Linux build (x86-64) runs the Mac game, and Learn & Play (the Windows game, translated as on the Mac),
and both load the same mods library, built here from the same sources as `rearmed-mods.so`: one file, in each
edition's mods folder, as the Mac's `.dylib` is. This folder has what the library takes from macOS and Linux has
under another name or not at all, and the build.

It needs RS Re-ARMed's Linux edition, 1.23.0 or later (its first release), which has the mods folder, edit groups,
mid points and the overlay and render APIs; Learn & Play needs the RS Re-ARMed after 1.23.0, the first with Learn &
Play on Linux.

On arm64 Linux, where RS Re-ARMed builds Learn & Play alone (not released), the same sources build for arm64
(`container-build.sh aarch64`, below), with plain `char` signed as on the Mac; there the settings app and `--install`
cover Learn & Play's folders alone.

## Build and install

```sh
linux/build.sh              # build/linux/rearmed-mods.so
linux/build.sh --install    # and copy it into each edition's mods folder (quit the game first)
./test.sh                   # the library's tests, and this folder's
```

It needs a C compiler and zlib's headers. With FreeType's and fontconfig's headers too (`pkg-config freetype2
fontconfig`) the mods' text shows; without them the library is built to draw none. Neither library is linked: they
are looked for when the first text is drawn, so the mods load on a system without them.

`--install` copies it into the mods folder of each edition installed in RS Re-ARMed's home
(`~/.local/share/rs-rearmed`, or `RS_NATIVE_HOME`): `mods/` for the Mac game, `learn-play/mods/` for Learn & Play.

The settings are `RSMods.ini` in the game folder, one for each edition (`~/.local/share/rs-rearmed/game`, and
`learn-play/game` for Learn & Play), written with its defaults at the first start; the settings app below edits
them. `RS_MODS_LOG=1` puts the library's lines in the game's log (`logs/last-run.log`, Learn & Play's in
`learn-play/logs/`).

## The settings app

```sh
linux/gui/rearmed-mods           # the app
linux/gui/rearmed-mods --menu    # add it to the desktop's applications menu (--no-menu takes it out)
```

Re-ARMed Mods as the Mac has it (`gui/`), for Linux: the same pages, mods, labels, settings and keys, in a window of
the desktop's own (Python 3 with GTK 3, which a Linux desktop has; nothing to build). It installs the library built
here into RS Re-ARMed's mods folders (the Mac game's and Learn & Play's, each one installed), updates or removes it,
and edits `RSMods.ini`: every change is saved at once, the file's comments and unknown keys are kept, and a change
made elsewhere is read back. A key is recorded by its place on the keyboard, which is what RS Re-ARMed gives the game.
F11 and Alt+Enter are RS Re-ARMed's full-screen keys on Linux and never reach the game, so the app doesn't record F11,
and shows one already in the file in orange. Where Learn & Play is installed, the switch at the bottom left (**Mac
game**, **Learn & Play**) goes between the two editions' `RSMods.ini`, as on the Mac; with Learn & Play alone, the app
opens on its folder. Backup Profile backs up the profiles of both, each into its own game folder.

## As an AppImage

```sh
linux/container-build.sh         # build/linux/Re-ARMed_Mods-<version>-x86_64.AppImage, in a container (podman or docker)
linux/container-build.sh --test  # the same after ./test.sh in the container, as a release is built
linux/container-build.sh aarch64 # build/linux-aarch64/Re-ARMed_Mods-<version>-aarch64.AppImage, for arm64 (not released)
linux/appimage.sh                # the same from this system's build (after linux/build.sh)
```

The packaged Linux edition, as the Mac has Re-ARMed Mods as an app: one file that opens the settings app above and
carries the library it installs. `container-build.sh` builds both in a container of Ubuntu 22.04 (`Containerfile`,
with FreeType's and fontconfig's headers), so the library and the AppImage run on any system with glibc 2.35 or
newer, as RS Re-ARMed's own AppImage does; `appimage.sh` fetches appimagetool and its runtime once, each a fixed
release checked against its SHA-256. It uses the system's Python 3 with GTK 3, and FUSE to mount itself (or
`--appimage-extract-and-run` without). The container is x86-64 on any machine, as the AppImage is (podman or Docker
on an Apple Silicon Mac emulates it, more slowly), or arm64 with `aarch64` (an x86-64 PC emulates it with qemu-user);
`appimage.sh` makes the AppImage of the library's machine, and refuses a library for any other.

From the AppImage, `--menu` keeps a copy of it in `~/.local/share/rearmed-mods/` and the menu's entry starts that,
so the download can go; an AppImage opened later while the menu has the app becomes that copy, so the menu starts
the newest one opened. `--no-menu` takes out the entry, the kept copy and its icon.

`gui/catalog.py` is the Mac app's `Catalog.swift` as Python data, and `test_gui.py` holds every list in it to the
Swift source, and which mods have settings, and the small print under them, to `ModSettings.swift`: a mod added to the
Mac app and not here fails a test. The settings themselves (keys, ranges, choices) are written in `gui/app.py` as in
`ModSettings.swift`, and no test compares them. The Mac app's own tests of the settings file, the store, the library
and the backups run on the Linux modules too. What differs: the Mac game's edition is named **Mac game** on the switch
(the Mac's says Mac), and with Learn & Play alone the app opens on Learn & Play's folder; a mod Linux has not got
(below) keeps its switch, so that one left on in a file from a Mac can be turned off, says so in its row, and shows no
settings.

## What is here

| File | In the place of |
|---|---|
| `compat/rsm_linux.h` | names of macOS's C library that the shared sources use (included before each of them) |
| `compat/CommonCrypto`, `compat.c` | Apple's AES and SHA-256: the profiles, the archives' tables of contents, the songs' note files |
| `compat/mach`, `compat.c` | Mach's memory calls: a read that fails where a plain one would fault (`process_vm_readv`), and what is mapped where (`/proc/self/maps`) |
| `compat/copyfile.h`, `compat.c` | `copyfile` |
| `compat/CoreAudio`, `compat.c` | the types of the game's own audio buffers, and the calls on devices Override Input Volume makes: RS Re-ARMed's own Core Audio layer, found in the program |
| `overlay.c` | Core Text and ImageIO: a line of text as a bitmap with its shadow (FreeType, the system's font for Helvetica Bold), and a screenshot as a PNG (zlib) |
| `platform.c` | AppKit's modifier keys (from SDL, which the game's shell is built on) |
| `test_compat.c` | the test of the digest and the cipher, the memory calls and the mappings, `copyfile`, and the overlay's text and PNG (not of the Core Audio calls or `platform.c`) |
| `gui/` | the Mac's settings app (`gui/`, Swift): the same app in Python and GTK |

The shared sources say `#ifdef __APPLE__` where they call AppKit, Core Text, Core Audio or OpenGL themselves:
`rsmods.c` (the modifier keys), `rsmods_overlay.c` (the text, the screenshot, and the drawing for RS Re-ARMed builds
without the overlay API, which no Linux build is), `mod_pitch_shifter.c` (the device's rate: the game's own here),
`discord_ipc.c` (where Discord's socket is: in the session's runtime folder, or in the Flatpak's or the Snap's folder
in it). Two mods have a Linux half of their own beside the Mac's:
`mod_sunlight.c` (the colour cube goes to RS Re-ARMed's shell, `rs_picture_grade`, which grades the shown frame
after the overlay, in the place of the Mac's Core Image filter) and `mod_secondary_monitor.c` (from its constructor it
asks RS Re-ARMed's program for the screen, `rs_window_screen`, which puts the window there before it first goes full
screen, as KWin keeps a full-screen window on its output: full screen goes to the chosen screen; a window does too on
X11, while Wayland places windows itself). `mod_screenshot_scores.c` only finds its folder its own way on Linux: the
pictures folder as the desktop names it (`XDG_PICTURES_DIR`; `~/Pictures` without one), and the `RSMods.ini` that `rsmods_ini.c` writes at the first start
says what differs on Linux. Override Input Volume is the Mac's source as it is. The note and highway colors, Rainbow
Notes and Seven-String's colours are the Mac's sources as they are too: they go through RS Re-ARMed's render API,
which the Linux build has on OpenGL (`linux/gl/render_gl.c` there), with the Mac's textures' hashes.

## Not there yet

- **Song Stems** and **Tone Host**: their helpers (`stems/`, `tonehost/`) are Mac programs. Without them the songs
  and the tones play as they are. Song Stems' mod stays off on Linux, so a switch left on in an `RSMods.ini` from a Mac
  makes no folder, reads no archive and adds no line to the volume mixer; the game's log says so once.

## Tried

On a PC with Bazzite (x86-64), with the game's own files and a development build of RS Re-ARMed's Linux edition from
before its first release: the library's tests and this folder's pass; the library loads, its hooks and mid points go
in, it reads the profiles and writes its backups; a volume key reaches the mod, which reads the game's mixer and shows
its line of text over the frame. With Seven-String Guitar and Plain Packages on, their 623 edits are written and 165
mid points hooked, and the game goes through the title, the profiles and the main menu into Learn a Song's list. All
of that with no window and no one playing.

Learn & Play, on the same PC, with a development build of the RS Re-ARMed after 1.23.0: the settings app on a home with
Learn & Play alone opens on its folder, installs the library into `learn-play/mods` and writes its `RSMods.ini` (as
`build.sh --install` does); the game loads the library (`rearmed-mods 0.22.0 loaded on win-x86, 38 mods`), and with
Seven-String Guitar and Plain Packages on, their 744 edits are written and 171 mid points hooked (34 more the Mac needs
are none there). It finds the overlay and render APIs, `rs_picture_grade` and the Darwin layer's Core Audio calls, and a
volume key reaches the mod, which reads the game's mixer and shows its line over the title screen. The colors' rules
find Learn & Play's textures by their hashes: with Custom String Colors, the renderer logs `a rule found its texture`
for both note ramps, and its texture log (`RS_GL_TEX_LOG`) has the lanes', gutters' and fret numbers' hashes too, none
of the Mac game's. With no window and no one playing, and no sound (so Override Input Volume found no device to set).

arm64, not on arm64 hardware: `container-build.sh --test aarch64` on the same PC, in an arm64 container emulated by
qemu-user, passes the same tests (but for two memory reads qemu-user can't make) and makes the arm64 AppImage. The
library links to the same 20 names of the runtime as the x86-64 one, and those and the names it looks up are all
exported by a development build of RS Re-ARMed's arm64 Learn & Play (or its renderer's library). That program loads no
mod under qemu-user (no system-call filter), so a stand-in for it loaded the library, which asked for the same hook
points, mid points and edit groups as the x86-64 library does.

On GitHub the Tests workflow (`.github/workflows/tests.yml`) runs the same tests with Docker, in the container the
AppImage is built in, with the settings app's window on a virtual display (Xvfb), and they pass there too.

Played on an Arch desktop (x86-64, NVIDIA's driver): a seven-string chart from RS Extended Range, converted from its
PC archive (`_rsxr_p.psarc`) to the Mac's (`_rsxr_m.psarc`) by RS Convert, is listed and plays with Seven-String
Guitar and Plain Packages on. The PC archive only renamed does not play: the game reads the Mac's archives, on Linux
as on the Mac.

Discord Rich Presence works with Discord on the Arch desktop (its test also answers as Discord does from each folder
the socket is looked for in: the session's runtime folder, the Flatpak's and the Snap's).

Start On Secondary Monitor on an Arch desktop with two screens left full screen on the main one, when the mod moved
the window once the game's first menu was up. Since the program places the window, in KWin's virtual session with two
screens (Wayland and X11), full screen is on the chosen screen, and so is a window on X11; on two real screens the game
starts on the chosen one too.
