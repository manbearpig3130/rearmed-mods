# rearmed-mods on Linux

RS Re-ARMed's Linux build (x86-64) runs the Mac game and loads the same mods library, built here from the same
sources as `rearmed-mods.so`. This folder has what the library takes from macOS and Linux has under another name
or not at all, and the build.

It needs an RS Re-ARMed Linux build that has the mods folder, edit groups and the overlay API, from the same
RS Re-ARMed version this library's README asks for.

## Build and install

```sh
linux/build.sh              # build/linux/rearmed-mods.so
linux/build.sh --install    # and copy it to ~/.local/share/rs-rearmed/mods (quit the game first)
./test.sh                   # the library's tests, and this folder's
```

It needs a C compiler and zlib's headers. With FreeType's and fontconfig's headers too (`pkg-config freetype2
fontconfig`) the mods' text shows; without them the library is built to draw none. Neither library is linked: they
are looked for when the first text is drawn, so the mods load on a system without them.

The settings are `RSMods.ini` in the game folder (`~/.local/share/rs-rearmed/game`), written with its defaults at
the first start. The settings app (`gui/`) is a Mac app: on Linux the file is edited by hand for now. `RS_MODS_LOG=1`
puts the library's lines in the game's log.

## What is here

| File | In the place of |
|---|---|
| `compat/rsm_linux.h` | names of macOS's C library that the shared sources use (included before each of them) |
| `compat/CommonCrypto`, `compat.c` | Apple's AES and SHA-256: the profiles, the archives' tables of contents, the songs' note files |
| `compat/mach`, `compat.c` | Mach's memory calls: a read that fails where a plain one would fault (`process_vm_readv`), and what is mapped where (`/proc/self/maps`) |
| `compat/copyfile.h`, `compat.c` | `copyfile` |
| `compat/CoreAudio` | the types of the game's own audio buffers (no function of Core Audio) |
| `overlay.c` | Core Text and ImageIO: a line of text as a bitmap with its shadow (FreeType, the system's font for Helvetica Bold), and a screenshot as a PNG (zlib) |
| `platform.c` | AppKit's modifier keys (from SDL, which the game's shell is built on), and the three mods below |
| `test_compat.c` | the test of all of the above |

The shared sources say `#ifdef __APPLE__` where they call AppKit, Core Text, Core Audio or OpenGL themselves:
`rsmods.c` (the modifier keys), `rsmods_overlay.c` (the text, the screenshot, and the drawing for RS Re-ARMed builds
without the overlay API, which no Linux build is), `mod_pitch_shifter.c` (the device's rate: the game's own here),
`discord_ipc.c` (where Discord's socket is), and the three mods that are the Mac's whole.

## Not there yet

- **Sunlight**, **Secondary Monitor** and **Override Input Volume**: each is written against a Mac framework (a Core
  Image filter on the window's layer, AppKit's windows, Core Audio's devices). On Linux each says so once in the log
  when its switch is on, and does nothing.
- **Note and highway colors**, and Seven-String's colours that go the same way: they need RS Re-ARMed's render API,
  which is its Metal renderer's. The Linux build draws with OpenGL, where the Mac has them off too.
- **Song Stems** and **Tone Host**: their helpers (`stems/`, `tonehost/`) are Mac programs. Without them the songs
  and the tones play as they are.
- **The settings app.**

## Tried

On Bazzite (x86-64) with the game's own files and RS Re-ARMed 1.21.0's Linux build: the library's tests and this
folder's pass; the library loads, its hooks and mid points go in, it reads the profiles and writes its backups; a
volume key reaches the mod, which reads the game's mixer and shows its line of text over the frame. With
Seven-String Guitar and Plain Packages on, their 623 edits are written and 165 mid points hooked, and the game goes
through the title, the profiles and the main menu into Learn a Song's list. All of that with no window and no one
playing: no mod has been played with on Linux yet, and no seven-string chart loaded.
