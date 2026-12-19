# rearmed-mods

[RSMods](https://github.com/Lovrom8/RSMods) for **RS Re-ARMed**, the native Apple Silicon port of Rocksmith 2014, and
some mods of its own. One library for both of RS Re-ARMed's apps, RS Re-ARMed and RS Re-ARMed Learn & Play, and a Mac app
to install and set it up. RS Re-ARMed's Linux edition, which runs the Mac game and Learn & Play on an x86-64 PC, gets
the same library built for Linux, one file for both games, with the same settings app in GTK, as an AppImage.

RSMods, "the Rocksmith Mods that nobody asked for", is a mod collection for the Windows version of Rocksmith
2014 Remastered, made by LovroM8 and Ffio1 with help from ZagatoZee, Kokolihapihvi and L0fka. rearmed-mods brings
many of its features to [RS Re-ARMed](https://github.com/bbelgg/rs-rearmed) on macOS and Linux: the same features, the
same `RSMods.ini` settings and the same default keys, rewritten for the Mac build of the game, which RS Re-ARMed's
Linux edition runs too.

All credit for the ideas, the features and their design goes to the RSMods team. This is an independent port:
not made or endorsed by the RSMods team, and not affiliated with Ubisoft. Rocksmith is a trademark of Ubisoft.

![Re-ARMed Mods.app, with the mods' pages in the sidebar and a mod's settings and keys under its switch](docs/images/app.png)

## Table of Contents

- [Requirements](#requirements)
- [Install](#install)
- [Settings](#settings)
- [Mods](#mods)
- [Not on macOS yet](#not-on-macos-yet)
- [Built into RS Re-ARMed](#built-into-rs-re-armed)
- [How it works](#how-it-works)
- [Troubleshooting](#troubleshooting)
- [Building and developing](#building-and-developing)
- [Credits](#credits)
- [License](#license)

## Requirements

- An Apple Silicon Mac with **RS Re-ARMed 1.5.1 or later** installed. The library is built on what 1.5.1 brought, the
  game's functions and data by name, so one file runs on both editions. With an older version it doesn't load.
- The string, note and highway colors need RS Re-ARMed 1.9.0, which has the game's color table by name
  and the render API, and the note and highway colors need its Metal renderer. Without them those mods stay off and the
  rest works. Sunlight needs the Metal renderer too.
- Show Current Note and Guitar Speak need RS Re-ARMed 1.11.0, which names the note the game hears; with an older one
  those two stay off. Show Current Accuracy, and the grey-note reset of looping and rewinding, need the game's note
  counts: in Learn & Play RS Re-ARMed 1.11.0 (in its Score Attack the accuracy needs 1.14.0, and the grey-note reset
  isn't there), on the Mac the RS Re-ARMed after 1.18.1. Prevent Buggy Tones and Custom Song List Titles need 1.11.0
  too, for its hook points on the tone change and a song list's name.
- Seven-String Guitar, Plain Packages and Nashville Numbers need RS Re-ARMed's edits and mid points: in Learn & Play
  from 1.12.0, on the Mac from 1.13.0; with an older one they stay off. RS Extended Range's native charts, 8-string
  guitars, 5/6-string bass, local co-op and the spacing keys need RS Re-ARMed 1.21.0: with 1.20.0 or older those
  parts stay off and the log names what is missing. Extended tones (Tone_E to Tone_Z) need RS Re-ARMed 1.22.0,
  released with this library. That RS Re-ARMed moved the
  added strings' lines into a group of their own (`seven_line`), so rearmed-mods 0.18.0 and older lose those lines
  on it: update both together.
- Pitch Shifter needs RS Re-ARMed's hook point on the guitar input: the Mac edition has it, Learn & Play from the RS
  Re-ARMed after 1.17.1. With an older one it stays off in Learn & Play.
- Song Stems needs RS Re-ARMed 1.12.0, for its hook point on the audio the game decodes, and macOS 15 or later for
  its helper; without them it stays off and the songs play as they are. A song whose archive another mod serves
  (RS Re-ARMed's file providers, 1.14.0) is found from that version on; before it, only archives that are files.
- macOS 13 or later for the app.
- To build from source: the Xcode command line tools (`xcode-select --install`), with Swift 5.9 or later.
- On Linux: an x86-64 PC with RS Re-ARMed's Linux edition, 1.23.0 or later (its first release); for Learn & Play,
  the RS Re-ARMed after 1.23.0, the first with Learn & Play on Linux. It has
  everything the mods above need from RS Re-ARMed, the note and highway colors and Sunlight on its OpenGL renderer.
  Every mod is there but Tone Host and Song Stems, whose helpers are Mac programs; the settings app shows the two as
  not on Linux. The AppImage runs on a system with glibc 2.35 (Ubuntu 22.04) or newer, and needs Python 3 with GTK 3,
  which a Linux desktop has, and FUSE. To build from source: a C compiler and zlib's headers, and FreeType's and
  fontconfig's for the mods' text ([`linux/README.md`](linux/README.md)).
- On arm64 Linux (not released), where RS Re-ARMed builds Learn & Play alone: the same library and app, built for
  arm64 with `linux/container-build.sh aarch64`, for Learn & Play's mods folder.

rearmed-mods doesn't change the game or RS Re-ARMed: it is one library in each edition's mods folder. Delete it and the game
is as before.

## Install

1. Download `Re-ARMed-Mods-<version>.zip` from the [Releases](https://github.com/glebb/rearmed-mods/releases) page
   and open it; you get **Re-ARMed Mods.app**. Move it to Applications.
2. Open it. The first time, macOS says it can't verify the developer: the app isn't notarized by Apple. Go to
   **System Settings › Privacy & Security**, scroll down, click **Open Anyway** next to Re-ARMed Mods, and
   confirm. (On older macOS: right-click the app, choose **Open**, then **Open** again.)
3. Quit RS Re-ARMed if it's running, and click **Install Mods** at the top of the app's window.
4. Start RS Re-ARMed as usual, and turn mods on in the app.

The app carries the mods library and copies it into `~/Library/Application Support/RS Re-ARMed/mods/`, and
`RS Re-ARMed/learn-play/mods/` if Learn & Play is installed, which the game loads at startup (it removes the download's quarantine flag from that copy, so only the app itself needs
**Open Anyway**). It checks that RS Re-ARMed is installed and new enough. When you download a newer version of
the app, it offers **Update Mods**; **Remove Mods** takes the library out again. A reinstall of RS Re-ARMed keeps
the mods folder.

On its first start with the mods, the game creates `RSMods.ini` in its game folder
(`~/Library/Application Support/RS Re-ARMed/game/`, `learn-play/game/` for Learn & Play) with every mod off but Backup
Profile, which is on as in RSMods.

### On Linux

1. Download `Re-ARMed_Mods-<version>-x86_64.AppImage` from the
   [Releases](https://github.com/glebb/rearmed-mods/releases) page, make it executable (`chmod +x`, or the file's
   properties in the file manager) and open it.
2. Quit RS Re-ARMed if it's running, and click **Install Mods** at the top of the app's window.
3. Start RS Re-ARMed as usual, and turn mods on in the app.

The AppImage is Re-ARMed Mods as the Mac has it, in GTK: the same pages, mods, settings and keys, and the same switch
between the Mac game's and Learn & Play's settings. It carries the library and copies it into RS Re-ARMed's Linux home,
`~/.local/share/rs-rearmed/mods/`, and `learn-play/mods/` if Learn & Play is installed, which the game loads at startup;
a newer AppImage offers **Update Mods**, and **Remove Mods** takes the library out again. `--menu`
(`./Re-ARMed_Mods-<version>-x86_64.AppImage --menu`) adds the app to the desktop's applications menu, with a copy of the
AppImage kept in `~/.local/share/rearmed-mods/`, so the download can go; `--no-menu` takes out the entry, the kept copy
and its icon. The game creates `RSMods.ini` in `~/.local/share/rs-rearmed/game/` (`learn-play/game/` for Learn & Play)
on its first start with the mods. More, and what differs from the Mac, in [`linux/README.md`](linux/README.md).

### From source

```bash
git clone https://github.com/glebb/rearmed-mods.git
cd rearmed-mods
./build.sh --install      # the library only, into the mods folders (quit the game first)
gui/build-app.sh --open   # the app, with the library inside
```

On Linux, `linux/build.sh --install` builds the library into RS Re-ARMed's mods folders, and `linux/gui/rearmed-mods`
is the settings app ([`linux/README.md`](linux/README.md)).

To uninstall, remove the mods in the app (or delete `rearmed-mods.dylib` from the mods folders), then delete the app
and, if you like, `RSMods.ini` in the game folder. On Linux, remove the mods in the app (or delete `rearmed-mods.so`
from `~/.local/share/rs-rearmed/mods/` and `learn-play/mods/`); if you added the app to the menu, run the AppImage with
`--no-menu`, which takes out the menu entry, the kept copy and its icon. Then delete the AppImage and, if you like,
`RSMods.ini` in the game folders (`~/.local/share/rs-rearmed/game/`, `learn-play/game/`) and the app's preferences
(`~/.config/rearmed-mods/`).

## Settings

The settings are in `RSMods.ini` in the game folder, one for each edition: the same sections (`[Toggle Switches]`,
`[Mod Settings]`, `[Keybinds]`, `[Audio Keybindings]`, `[String Colors]`, `[Highway Colors]`, `[Guitar Speak]`,
`[SongListTitles]`, `[GUI Settings]`) and keys as RSMods on
Windows, so an `RSMods.ini` from Windows works too. Seven-String Guitar, which RSMods hasn't, has `[Seven String]`. Custom Tunings, the default tones and the number of song lists,
which RSMods keeps in its app, have `[Custom Tunings]`, `[Default Tones]` and `NumberOfSongLists` here.
The mods re-read the file while the game runs: a change takes effect within a second, no restart.

**Re-ARMed Mods.app** (in `gui/`) edits it, with the labels of the Windows RSMods GUI: the mods are on the sidebar's pages by what
they change (**Screen**, **Highway & Neck**, **Colors**, **Practice**, **Sound & Tones** and so on), each with a switch, and a mod that is on shows its
settings and its keys under it (click a key field, press a key); **Keybindings** has every key, and the search field finds a mod by name. The switch at the bottom left goes
between the two editions' settings. On Linux the AppImage's app (in `linux/gui/`) is the same, its switch named
Mac game and Learn & Play.
Or edit the file in any text editor.

Keys are letters, digits, `F1`-`F20` or Windows `VK_` names (as RSMods writes them), mapped to the Mac keys.
Function keys may need **Fn** on a Mac keyboard. Where RSMods uses Ctrl + a key (for example to lower a value),
it's the Control key.

## Mods

What each mod does, its settings, and how it differs from RSMods on Windows.

* **Allow Riff Repeater Speed Above 100%**
  * In a song, the speed key raises the song speed by `RRSpeedInterval` percent; Control + the key lowers it
    (6.25% to 400%). The speed shows at the top of the screen and, after each change, in
    `riff_repeater_speed.txt` in the game folder, for stream overlays.
  * `[Toggle Switches] RRSpeedAboveOneHundred`, `[Mod Settings] RRSpeedInterval` (2), `[Keybinds] RRSpeedKey` (R)

* **Linear Riff Repeater**
  * The Riff Repeater slider's percent is the song speed: 68% plays at 68%, not at about 50%.
  * `LinearRiffRepeater`

* **Enable Looping**
  * In Learn a Song and Non-Stop Play, the loop start key sets the loop's start at the song position and the
    loop end key its end; past the end the song goes back to the start, `LoopingLeadUp` ms early. The loop shows
    at the top. Control + loop start clears the loop, Control + loop end clears its end. Leaving the song or
    opening Riff Repeater clears it.
  * `AllowLooping`, `[Mod Settings] LoopingLeadUp` (0), `[Keybinds] LoopStartKey` (Y), `LoopEndKey` (U)
  * While paused in a loop the game's grey-note time is the loop's start, as RSMods sets it: notes before that time
    are grey and not detected, and the game sets it to where the song paused, so the notes of the loop count again.
    Needs RS Re-ARMed 1.11.0 (in Learn & Play, in Learn a Song). In a run on the Mac the time went back to the loop's
    start at each pause in the loop; how the notes look after it hasn't been watched yet.

* **Allow Rewinding**
  * The rewind key moves the song back `RewindBy` + `RewindLeadup` ms.
  * `AllowRewind`, `[Mod Settings] RewindBy` (5000), `RewindLeadup` (2000), `[Keybinds] RewindKey` (Z)
  * The grey-note time goes back too, `RewindLeadup` ms before where the song goes (near the song's start, to the
    start), as RSMods does, so the notes from there count again. Needs RS Re-ARMed 1.11.0 (in Learn & Play, in Learn a
    Song).

* **Show Song Timer**
  * The song position at the top right: in every song (`ShowSongTimerWhen = automatic`) or shown and hidden with
    the key (`manual`, the key works in both).
  * `ShowSongTimer`, `ShowSongTimerWhen` (manual), `[Keybinds] ShowSongTimerKey` (I)
  * Different: the position comes from the game's audio engine. It appears once the song's audio plays, a few
    seconds in.

* **Control Game Volume**
  * Each channel's key raises its volume by `VolumeControlInterval`, Control + the key lowers it; the changed
    channel shows at the top left. Hold the mixer key to see every channel. The mute keys mute and unmute player
    1 and 2 (they work with this mod off too).
  * `VolumeControl`, `[Mod Settings] VolumeControlInterval` (5), `[Audio Keybindings]`: master 5, song 6,
    player 1 7, player 2 8, microphone 9, voice-over 0, SFX S, mixer P, mute player 1 X, mute player 2 C,
    change selected volume B
  * Different: the changed channel's volume hides again after 3 seconds. With Song Stems on, its part has a line too
    (Guitar in Song or Bass in Song, `SongStemVolumeKey`, 4). The keys it acts on don't reach the game: in
    Learn & Play, 4 in a song with stems no longer switches the tone as well (in a song without stems it still does).

* **Remove Song Previews**
  * No previews while you browse the song lists.
  * `SongPreviews`

* **Autoload Last Used Profile**
  * At startup the game goes straight into the profile at the top of the list (the last used one), or the one named in
    `ProfileToLoad`.
  * `ForceProfileLoad`, `ProfileToLoad` (empty)
  * Different: RSMods presses Down until the game highlights the name. Here the list comes from the profiles' own list
    (`LocalProfiles.json`, read with the game's key), last used first as the game shows it: the mod presses Down as many
    times as the profile is down the list, then Enter. A name that isn't there enters nothing, as in RSMods.

* **Force ReEnumeration**
  * The game finds songs you added without a restart: with the key (`manual`) or automatically when the number of
    files under `dlc/` changes (`automatic`, checked every `CheckForNewSongsInterval` ms).
  * `ForceReEnumeration` (off / manual / automatic), `[Mod Settings] CheckForNewSongsInterval` (5000),
    `[Keybinds] ForceReEnumerationKey` (F)
  * Different: RSMods' "Enumerate" entry in the main menu is not a mod here: [RS Re-ARMed has it](#built-into-rs-re-armed).

* **Override Input Volume**
  * Keeps an input device, such as the Real Tone cable, at `OverrideInputVolume` percent (17 is the game's
    default), checked every 2 seconds.
  * `OverrideInputVolumeEnabled`, `OverrideInputVolumeDevice`, `[Mod Settings] OverrideInputVolume` (17)
  * Different: the device is part of its name as macOS shows it (Audio MIDI Setup), e.g.
    `Rocksmith USB Guitar Adapter`; empty means the default input. Not in RSMods: several devices, separated by
    `;`, each optionally with its own percent:
    `OverrideInputVolumeDevice = Rocksmith USB Guitar Adapter; Rocksmith Game (OBS) = 100`.
  * On Linux the device is named as RS Re-ARMed's Linux edition names an input, after its card.

* **Screenshot Scores**
  * 8 seconds after a score screen opens (Learn a Song, Score Attack, Duet, Head-to-Head), the screen is saved.
  * `ScreenShotScores`
  * Different: RSMods presses F12 for a Steam screenshot. RS Re-ARMed runs without the Steam client, so the mod
    saves the picture itself, as a PNG in `~/Pictures/RS Re-ARMed/` (`<song key> <date> <time>.png`; a `/` or `:`
    in a custom song's key becomes `_`).
  * On Linux the folder is `RS Re-ARMed` in your Pictures folder, which the desktop may name in its own language
    (`XDG_PICTURES_DIR` in `~/.config/user-dirs.dirs`; `~/Pictures` without one).

* **Bypass 2+ Real Tone Cable Popup**
  * No popup when two Real Tone cables are connected.
  * `BypassTwoRTCMessageBox`
  * Different: the game may still show its warning as a notification for 10 seconds.

* **Play Audio In Background**
  * The song keeps playing, with sound, while another app is active.
  * `AllowAudioInBackground`

* **Prevent Pause Mid Song**
  * The same in songs only: another app coming to the front doesn't pause the song.
  * `PreventMidSongPause`

* **Prevent Buggy Tones**
  * In some songs the tone system gives up and plays the clean tone whatever you choose, until a restart: a tone change
    that never ends makes every later one wait for it. With this on, a new change goes ahead.
  * `FixBrokenTones`
  * As RSMods, which jumps past the wait in the game's code; here a hook on the tone change clears what makes it wait.
    Needs RS Re-ARMed 1.11.0, which has the hook point. Not yet checked in the game (the bug is rare).

* **Custom Non-Stop Play Timer**
  * Non-Stop Play waits `CustomNSPTimeLimit` ms between songs instead of 10.99 seconds (2 to 60 seconds).
  * `UseCustomNSPTimer`, `[Mod Settings] CustomNSPTimeLimit` (10000)
  * As RSMods, it changes the game's constant the countdown is measured against. The library finds it by its value, which
    each game's image has once.

* **Start On Secondary Monitor**
  * When the game starts, its window moves to the screen whose top left corner is `SecondaryMonitorXPosition`,
    `SecondaryMonitorYPosition`: in points, from the top left of the main screen, down. The app's **Screen** list fills
    them in from the screen picked, and its **Other position** shows them to type.
  * `SecondaryMonitor`, `[Mod Settings] SecondaryMonitorXPosition` (0), `SecondaryMonitorYPosition` (0)
  * On the Mac, as in RSMods, it's meant for the game in a window, at that screen's size. In full screen the window
    fills that screen, but the game keeps the resolution of the main screen, and its own full screen switch brings it
    back there.
  * On Linux the game starts on that screen: RS Re-ARMed's Linux program puts its window there before it first goes
    full screen (`rs_window_screen`), as a full-screen window can't be moved to another screen afterwards. Full screen
    goes to that screen; a window does too on X11, while on Wayland the desktop places windows. The corner is in the
    desktop's own pixels (logical pixels on Wayland), not from the main screen: GTK has none on Wayland. Full screen
    suits it there too: the game takes that screen's resolution.

* **Toggle Loft**
  * The venue behind the note highway goes black, for example to key it out in OBS with a Luma Key, as on
    Windows (see RSMods' FAQ). Turn off Venue Mode in the game's settings too.
  * `ToggleLoft`, `ToggleLoftWhen` (manual: the key; song: in songs; startup: always),
    `[Keybinds] ToggleLoftKey` (T)
  * Different: besides the loft camera that RSMods changes, the Mac build draws the song's backdrop, the venue's
    props and floor, and your tone's amps and cabinets separately; they are all hidden, with the surface under the
    strings (the guitar's fret board and neck) and, in a song, the haze around the strings. In lessons (Guided
    Experience) the loft stays, as in RSMods. Gear the game adds while the loft is off (a tone change) disappears
    within 15 seconds. RSMods' green screen wall is not on macOS yet.

* **Remove Headstock**
  * Hides the headstock and tuning pegs, in songs (`song`) or everywhere (`startup`).
  * `Headstock`, `RemoveHeadstockWhen` (song)

* **Remove Skyline**
  * Hides the phrase bars (dynamic difficulty) at the top of the screen, in songs or everywhere.
  * `Skyline`, `ToggleSkylineWhen` (song)

* **Remove Lyrics**
  * Hides the lyrics, with the key (`manual`) or always (`startup`).
  * `Lyrics`, `RemoveLyricsWhen` (manual), `[Keybinds] RemoveLyricsKey` (L)

* **Fretless Mode / Remove Inlays / Remove Lane Markers**
  * Hide the fret wires, the position dots on the neck, and the lane lines on the highway.
  * `Fretless`, `Inlays`, `LaneMarkers`

* **Remove Fingerprints**
  * Hides a chord's hand indicators on the neck: the fingerprints and their finger numbers.
  * `RemoveFingerprints`
  * Different: the game shows and hides these itself, so they are shrunk to nothing rather than switched off. Ones the game
    makes during a song go within 15 seconds. Not yet checked in the game.

* **Greenscreen Wall**
  * Only the wall behind the stage goes black; the amps and the rest stay. Toggle Loft, when the loft is off, wins. With
    Toggle Loft on `song` or `startup`, lessons (which keep the loft) lose their wall instead, as in RSMods.
  * `GreenScreenWall`
  * Different: the Mac build draws the wall, its trim and its wiring as separate objects (`backwall_*`); all go. Not yet
    checked in the game.

* **Custom String Colors**
  * The strings and what the game makes from them (glow, inactive, tuning pegs, text), for normal and colorblind
    mode. The notes follow unless they have their own colors.
  * `CustomStringColors = 2`, `[String Colors]` `string0_N` to `string5_N`, `string0_CB` to `string5_CB` (RRGGBB)
  * Different: each kind of color is made from your color as the game makes its own, from the game's table.

* **Separate Note Colors**
  * The notes get their own colors.
  * `SeparateNoteColors = on` with `[Mod Settings] SeparateNoteColorsMode = 2`, `[String Colors]` `note0_N` and so on

* **Rainbow Strings / Rainbow Notes**
  * The key turns it on and off: a turn of the colors in about three seconds. Rainbow notes work in a song.
  * `RainbowStrings`, `RainbowNotes`, `[Keybinds] RainbowStringsKey` (V), `RainbowNotesKey` (N)

* **Extended Range Support**
  * In a song tuned low enough for a 7-string guitar or a 5-string bass, and in its tuner, the strings and notes take
    extended range colors: ZZ's (`CustomStringColors = 1`: the game's colors a string down, a green for the low string),
    your colorblind colors (`2`, the Colors page), or the game's colorblind colors (`0`). The key turns it on or off for the
    song.
  * `ExtendedRange`, `ExtendedRangeDropTuning`, `ExtendedRangeFixBassTuning`, `[Mod Settings] ExtendedRangeModeAt` (-5:
    a lowest string at B or lower), `[Keybinds] ToggleExtendedRangeKey` (E)
  * RSMods' rule: a drop tuning counts from two semitones lower unless `ExtendedRangeDropTuning` is on, and a bass tuned an
    octave down (A220) an octave lower.
  * Different: RSMods reads the tuning from the game's tuner in memory. Here it comes from the song's archive (each
    arrangement's manifest has it): the library lists the manifests of `songs.psarc` and every archive in `dlc/` once
    (about two seconds, on its own thread, and again when a song isn't there), reading their encrypted tables with the
    game's key. The tone says guitar or bass; when the song's arrangements for it differ (a low lead, a standard rhythm),
    the colors change only if all call for it, and the key is there for the rest. RSMods turns the game's colorblind mode
    on; here the game's mode stays and both color sets get the extended range colors. Needs what the colors need.

* **Show Current Note**
  * The note you play, as the game hears it, as `E2`: in a song left of the middle, a little below it; elsewhere at the
    top, as `Current Note: E2`.
  * `ShowCurrentNoteOnScreen`
  * As RSMods, it reads the note from the game's pitch detection, which RS Re-ARMed names for mods from 1.11.0. With an
    older RS Re-ARMed it stays off, and the log says so. Checked on the Mac with a guitar (single notes, open low E to the 18th
    fret of the high E); not yet in Learn & Play or with a bass.

* **Guitar Speak**
  * In the menus, each new note you play presses the key set to it: Delete, Space, Enter, Tab, Page Up and Down, the
    arrows, Escape, the brackets, tilde, slash, Option. The close note stops it, and starts it again. Off in songs,
    lessons and calibration, and in the tuners unless `GuitarSpeakWhileTuning` is on.
  * `GuitarSpeak`, `[Guitar Speak]` `GuitarSpeakDeleteWhen` to `GuitarSpeakAltWhen`, `GuitarSpeakCloseWhen` (MIDI notes;
    0 none; E3, the low E's 12th fret, is 52), `GuitarSpeakWhileTuning` (off). The app's Profiles & Menus page sets them.
  * The notes are the game's, as for Show Current Note, and a new note is what RSMods counts as one: another note, or a
    note after the last one ended. Needs RS Re-ARMed 1.11.0. Not yet checked in the game.

* **Show Current Accuracy**
  * In a song, once it plays, the notes you hit out of the notes played so far, as `87.50%`, under the song timer
    (100% before the first note).
  * `DisplayCurrentAccuracy`
  * The counts are the game's own, the ones RSMods reads on Windows; on the Mac one set serves Learn a Song and Score
    Attack. On the Mac they are reached as the game's own code reaches them, from the game that runs now to its
    component of the counts' type, by names of the RS Re-ARMed after 1.18.1: with an older one nothing shows there.
    (Until 0.18.0 they were reached by a path from the song's menu that had been read in runs. It held in some runs
    and not in others, so the accuracy showed in some and not in others; it is not followed any more.) Seen
    in Learn a Song on the Mac on 2026-11-23, with a game built from RS Re-ARMed's main and the names: the accuracy
    showed and counted, playing and after a pause. Score Attack has not been run with it. In Learn & Play they are reached by RSMods' own path, in Learn a Song, playing
    and paused; its Score Attack counts in another object, read by RSMods' path to it, which RS Re-ARMed 1.14.0 names
    (seen in Score Attack, 2026-11-10); with 1.13.0 or older nothing shows there.
  * Different: RSMods shows 0.00% in the song's other menus (Riff Repeater, the tuner, the mixer); here nothing shows
    there.

* **Custom Song List Titles**
  * Your own names for the song lists in the game's menus, such as Learn a Song's song list filter and Non-Stop Play's
    choice of list. A list without one keeps the game's name (SONG LIST 1 and so on); All Songs and Favorites keep theirs.
  * `CustomSongListTitles`, `[SongListTitles]` `SongListTitle_1` to `SongListTitle_20` (empty). The app's Songs & Lists page
    sets them.
  * As RSMods, the title takes the place of the name the game builds for a list, the localized "SONG LIST" and its number.
    RSMods changes that function's code; here a hook point on it (RS Re-ARMed 1.11.0) puts the title in after it. Lists 7
    to 20 are the ones [More Song Lists](#more-song-lists) (or RSMods' app on Windows) adds to a profile: they get their
    titles too, but Non-Stop Play still offers only the first six ([below](#not-on-macos-yet)). Seen on the Mac in
    Learn a Song's song list filter, the song list chosen there and Non-Stop Play's choice of list, with short titles
    and titles longer than the game's name; not yet in Learn & Play.
  * Different: RSMods has no switch, its titles are always on, and a list without one is called SONG LIST, with no
    number.

* **More Song Lists**
  * Your profiles get more song lists than the game's six, up to 20. The game's menus size themselves from a
    profile's lists (Learn a Song's song list filter, the song list editor, adding a song to a list: RSMods' notes, on
    Windows), and Custom Song List Titles names them. Non-Stop Play still offers the first six
    ([below](#not-on-macos-yet)).
  * `MoreSongLists`, `[Mod Settings] NumberOfSongLists` (6 to 20; 6). The app's Songs & Lists page sets the number.
  * As RSMods' app (Profile Edits, Add New SongList), an empty list is added after the last in the profile's
    `SongListsRoot`; the rest of the game sizes itself from that list. When the game starts, on its first frame
    and before it reads a profile, the library gives every profile in the save folder in use that many lists, and
    writes a profile only when it changes, as the game writes one (checked on four of the Mac's profiles: the same
    bytes up to the data's end), and only once the new file reads back. The game then saves the lists as its own.
    Checked on the Mac: four profiles went from 6 to 8 lists at the start, Learn a Song had them, and the game's own
    save of a profile kept all 8. Not yet in Learn & Play.
  * Different: RSMods' app changes the profile you choose, a list at a time, and removes the newest list whatever is in
    it. Here the number is for every profile; with a lower number the last lists go only while they are empty (a
    list with songs stays: take its songs out in the game first). Off, the profiles stay as they are. A profile
    made while the game runs gets its lists at the next start. With [Backup Profile](#backup-profile) on, the app
    backs the profiles up when it opens, before the game's next start changes them.

* **Custom Tunings**
  * The game knows your tunings by name: a song in B Standard is B Standard in the song list, the song's details and
    the tuner, not CUSTOM TUNING.
  * `CustomTunings`, `[Custom Tunings]`: one line a tuning, its name = the six strings' semitones from E standard, low
    string first (`B Standard = -5 -5 -5 -5 -5 -5`). A new `RSMods.ini` has nine common ones (F Standard, C# Drop B,
    C Drop Bb, B Standard, B Drop A, Bb Standard, A Standard, Double Drop D, Open C); the app's Songs & Lists page edits them,
    and Add Common Tunings adds those to a list. A tuning with the same strings as one of the game's takes its place.
  * As RSMods, it adds the tunings to the game's `manifests/tuning.database.json`, and each name to the localization
    (`localization/maingame.csv`) under an id the file hasn't from 37500 on. RSMods' app writes them into `cache.psarc`;
    here `cache.psarc` stays as it is, and the library gives the game its own copies of the two archives they are in
    when the game opens them ([below](#how-it-works)), made again at every start (about a quarter of a second). From
    the game's next start, as it reads them once. Checked on the Mac: B Standard and C# Drop B songs are named so in
    the song list.
  * Different: RSMods' app has its own list (with a few more tunings) and no switch; here the list is in
    `RSMods.ini`, and the switch turns it off without restoring anything. In Learn & Play the library's archives are in
    its game folder's `Update` folder (`rearmed-mods-cache7.7z`, `rearmed-mods-cache4.7z`), next to RS Re-ARMed's.

* **Change Default Tones**
  * The game's default tones, slot 1 of the tone stick when the game loads up (Rhythm, Lead and Bass) and each
    Guitarcade game's, become tones you saved in your profiles.
  * `DefaultTones`, `[Default Tones]` `Rhythm`, `Lead`, `Bass`, and the Guitarcade games' by their tones' names
    (`TempleOfBends` to `GoneWailin`): a tone's name as you saved it (the tone designer's Save); empty keeps the
    game's. The app's Sound & Tones page lists your saved tones: the library writes their names to `rearmed-mods/tones.txt` in
    the game folder when the game starts.
  * As RSMods, the game's tone (`manifests/tonemanager.database.json`) takes the saved tone's gear; the emulated bass's
    is left alone, as in RSMods. From the game's next start. The library logs the tones it set; not yet checked by ear.
  * Different: the tone's volume comes with it, so it sounds as it does where you saved it. The Guitarcade games'
    tones are found by their keys.

* **Backup Profile**
  * Your profiles are backed up to `Profile_AutoBackups/<account>/` in the game folder: by the game, at most every 10
    minutes and only when they changed (the last hour, 6 hourly, 4 quarter-daily and 30 daily are kept), and by the app
    when it opens (`Before GUI`, the newest `NumberOfBackups`). `howto.txt` there says how to restore one.
  * `[GUI Settings] BackupProfile` (on, as in RSMods), `NumberOfBackups` (50)
  * The same folders and names as RSMods. A backup shares the files that didn't change with the one before it (hard
    links).

* **Custom Highway Colors**
  * The lanes (numbered and unnumbered go together), gutters and fret numbers. A color left empty stays the game's.
  * `[Highway Colors]` `CustomHighwayColors`, `CustomHighwayNumbered`, `CustomHighwayUnNumbered`, `CustomHighwayGutter`,
    `CustomFretNubmers` (spelled so on Windows too)

* **Nashville Numbers** (not in RSMods)
  * In a song, its chord as a numeral of the song's key: `IV`, `vi`, `♭VII`, `V7`, `Vsus`, `I/3` (or as Nashville
    numbers, `4`, `6m`, `♭7`, `57`, `5sus`, `1/3`), right of the middle, with the next chord and the key under it. The
    chords are the song's harmony throughout, as a chart has it, whatever the part you play plays: worked out from
    all the song's parts, the bass for the roots, a chord a bar (two where it clearly changes in the middle), and a
    riff as the chord it sits on. With `NashvilleChords = charted` it shows the chords of the part you play instead,
    each while it rings.
  * `NashvilleNumbers`, `[Mod Settings] NashvilleStyle` (roman; or numbers), `NashvilleMinor` (tonic: Am is `i` / `1m`;
    or relative: counted from the relative major, Am is `vi` / `6m`), `NashvilleDetail` (simple: as a Nashville chart
    writes a chord, its job and not its voicing, with no power chord `5`, sus2, add9, 6 or maj7, a 9 as its 7, sus4 as
    `sus`; or full: as its notes name it), `NashvilleChords` (song; or charted), `[Keybinds] NashvilleKeyKey` (Q),
    `[Nashville Keys]` `<SongKey> = <key>` (`D`, `F#m`, `Bb`)
  * Songs don't say their key, so it's guessed from the notes of all the song's arrangements, read from its archive as
    it loads. On the songs on disc whose key is known it guesses the tonic right for 44 of 50, and the right one is its
    second guess for 3 more: songs on a ♭VII (I-♭VII-IV) may come out a fourth up. The key gives the song its next
    guess and keeps it in `[Nashville Keys]`; Control + the key goes back to the guess. The chords are named from their
    notes (the chart's own names are often missing). Keys are at the chart's pitch, which isn't always the record's.
  * The song's harmony was checked on the songs on disc: for each guitar part's chords, the harmony worked out from the
    song's other parts has the root right for 77% of them, and for 85% the change is there half a bar early or late;
    the chord changes every 1.4 bars on average. Most of the rest is a bass on another note (a walking bass, a pedal)
    taken for the root. `tests/probe_harmony.c` runs the check, and prints a song's chart.
  * Needs the song-load point Tone Host uses: on the Mac RS Re-ARMed 1.13.0, in Learn & Play 1.12.0. Seen in songs on
    the Mac; not yet run in Learn & Play.

* **Camera Director** (not in RSMods)
  * Your own view of the note highway. In a song the keys zoom it, raise the camera, move it sideways and tilt it,
    Control + key the other way, and the reset key goes back to the game's view. The game's camera still follows the
    song and the stage stays where it is. Two players are untested.
  * `CameraDirector`, `[Mod Settings]` `CameraZoom` (100; 60 to 160), `CameraHeight` (0; -10 to 20), `CameraSide` (0; -20 to
    20), `CameraTilt` (0; -15 to 15), `[Keybinds]` `CameraZoomKey` (K), `CameraHeightKey` (H), `CameraSideKey` (D),
    `CameraTiltKey` (M), `CameraResetKey` (J)

* **Sunlight** (not in RSMods)
  * For a screen outdoors. The key goes through off, bright and daylight. Bright lifts the picture and brings every
    color up to one luminance. Daylight, in a song, turns it over: a white highway with dark notes, as dark on white
    stays readable in the sun. In the menus daylight is bright. In a song the venue goes too, as with the loft off.
  * `Sunlight`, `[Mod Settings] SunlightMode` (1; 0, 1 or 2), `[Keybinds] SunlightKey` (G)
  * The picture is changed by a filter on the game's window, so it needs no new RS Re-ARMed, and screenshots from the
    mods show the frame before it. Checked in the Mac edition, in a window and in full screen; not yet in Learn & Play.
    On Linux RS Re-ARMed's Linux edition grades the frame it shows itself, after the mods' text.

* **Your Own Plug-in (ToneHost)** (not in RSMods)
  * `rs-tonehost`, an add-on in [`tonehost`](tonehost/README.md), plays the guitar through an Audio Unit, such as Helix
    Native, and follows the game's tones. The game starts the host (again when it has ended: it ends by itself
    while ToneHost is off), and the game's guitar is silent while it runs; the guitar fader and the volume keys still
    work. Without the host the game keeps its tones. The app carries the host: with Helix Native on the Mac, Set Up
    Helix Native in this mod's settings installs it and makes a sound for every amp of the game, with nothing to do by
    hand; for another plug-in, Install Tone Host and then Add a Plug-in. When the host installed isn't the one the app
    carries, after an update of the app, Update Tone Host puts the app's in and keeps your plug-ins, their sounds and
    your settings.
  * Once it is set up, the app's settings for this mod choose the plug-in, the interface the guitar is on, its channel
    and gain, and where the sound goes. Each interface chosen is kept, so with one unplugged the host takes another
    that is connected. A plug-in can be chosen once its setup has finished: it is installed, every sound it needs is
    saved, and each has played through the plug-in in a check nobody hears. One that isn't is named with what it lacks.
  * Add a Plug-in, there too, takes any Audio Unit effect: you set a clean and a driven sound in the plug-in's own window
    with the guitar playing, and the host plays the one that fits the game's tone. Helix Native has a setup of its own
    that follows every amp of the game.
  * `ToneHost`
  * Not on Linux: `rs-tonehost` is a Mac program (Audio Units). There the game keeps its tones, and the app shows the
    mod as not on Linux.

* **Song Stems** (not in RSMods)
  * Takes the guitar or the bass out of the song you play, at a level of your own: 0% takes the part out, 100% is the
    song as it is. A bass tone takes out the bass, any other tone the guitar. The level is a line of the volume mixer
    (Guitar in Song or Bass in Song) with its own key, and stays for the songs after. Riff Repeater, rewinds and the
    game's volume sliders work as before.
  * `rs-stems`, an add-on in [`stems`](stems/README.md), separates each song with Demucs on the Neural Engine, a few
    seconds before it starts, and keeps the songs you play most in a cache of a fixed size. The game starts it, and again when it
    has ended (it ends by itself while Song Stems is off). Until a
    song is ready, and without the add-on, the song plays as it is. The app carries it, with its model and Demucs'
    licence, and installs it with the mods on macOS 15 or later (its model is converted for it); the mod itself runs
    where the game does.
  * `SongStems`, `[Mod Settings] SongStemsGuitarLevel` (0), `SongStemsBassLevel` (0), `SongStemsCacheMB` (500),
    `[Audio Keybindings] SongStemVolumeKey` (4)
  * Needs RS Re-ARMed 1.12.0 (the hook point `ak_src_submit` and the codebook names).
  * Not on Linux yet: `rs-stems` is a Mac program (Core ML on the Neural Engine). There the mod stays off and the songs
    play as they are, whatever `SongStems` says (the log says so once), and the app shows it as not on Linux.

* **Pitch Shifter** (not in RSMods)
  * Shifts your guitar a few semitones down (or up) before the game hears it, so a song in another tuning is played
    without retuning: `-1` plays a song in E flat on a guitar in E, `-2` one in D. The game is given the shifted
    guitar as its input, so note detection, the tuner and the tones follow. It moves the whole guitar: a drop tuning
    still needs its one string retuned.
  * A song off concert pitch (E Standard at A428, as Castles Made of Sand) is met by `PitchShifterA4`, the A your
    guitar sounds at in place of its own 440 Hz: the shift is the semitones and that together (A428 is 0.48 of a
    semitone down). Control with the down or up key moves it a hertz while you play (A439, A438, and so on). A key
    without Control first drops it again, for the nearest semitone to where the shift stood, and changes the shift by
    a semitone from the next press on.
  * With `PitchShifterAuto` on, the mod sets both for each song by itself, from the song's tuning and your guitar's
    own (`PitchShifterGuitarTuning`, semitones from standard: 0 a guitar in E, -1 one in E flat): a song in E flat
    gets `-1` on a guitar in E, and Castles Made of Sand, at 45 cents down, A429. It sets them as the song's preview
    plays in a song list, so the tuner before the song already hears the shifted guitar, and the keys still change
    them for that
    song. A drop or open tuning counts as the tuning most of its strings are in (Eb Drop Db as E flat, DADGAD as E),
    a bass by its four strings, and with a bass tone it is the bass arrangement's tuning. Where a song's lead and
    rhythm are tuned apart, it is the lead's in the song list, and the tuning of the arrangement you picked from the
    moment the tuner before the song opens (that needs RS Re-ARMed 1.13.0, Learn & Play 1.12.0, as Nashville
    Numbers).
  * The shifter (`pitch/splice_shift.c`, with its bench and what it found in [`pitch`](pitch/README.md)) starts a
    note half a millisecond to a millisecond late; while chords and low notes ring on it runs up to 30 ms behind
    and catches up at the next note, and a note from about F3 up that rings alone is kept within 1 to 6 ms.
    Shifted up it runs behind for as long as notes ring, with no catching up at a note: 3 to 11 ms at two
    semitones up, 15 to 21 at twelve. Upward shifts have been measured, not played.
  * The down and up keys change the shift by a semitone while you play, and the shift shows for a moment when it
    changes. With Your Own Plug-in (Tone Host) on, the host shifts the guitar for the plug-in by the same amount,
    since it reads the guitar itself; it needs the host of this version.
  * Every guitar input is shifted by the same amount, Player 2's too. The idea is from
    [RocksmithAudioBridge](https://github.com/Cheesewizard/RocksmithAudioBridge)'s Drop Pedal, and so is following
    the song's tuning from a guitar tuning you set once: its Drop Pedal does that with its base tuning.
  * `PitchShifter`, `PitchShifterAuto`, `[Mod Settings] PitchShifterSemitones` (-1; -12 to 12), `PitchShifterA4`
    (440; 415 to 466), `PitchShifterGuitarTuning` (0; -12 to 12),
    `[Keybinds] PitchShifterDownKey` (,), `PitchShifterUpKey` (.)
  * Needs the hook point `si_io`: the Mac edition has it, Learn & Play from the RS Re-ARMed after 1.17.1 (with an
    older one the mod stays off there). Played with a guitar in the game on 2026-11-19: it works and sounds good. In
    a Learn & Play run a test tone written into the input came out of the game's note detection two semitones lower
    with the shift at -2. Following the song's tuning was run in the game on 2026-11-23 over forty
    songs' previews, among them songs in E flat and songs off concert pitch, and set what their manifests call for;
    A song with its lead in E and its rhythm in D went to `-2` as
    the tuner opened for the rhythm and stayed there into the song, and to `0` for the lead: in Learn & Play (a build
    of RS Re-ARMed after 1.17.1) with the mod as it is, on the Mac with the mod before its last two changes. It has
    not been played with a guitar.

* **Discord Rich Presence** (not in RSMods)
  * Discord shows "Playing RS Re-ARMed" on your profile, and while you play a song its title, its artist and the game
    mode (Learn a Song, Non-Stop Play, Score Attack), with the time since the song began. In the menus it says so.
    It goes when the mod is turned off and when the game quits.
  * Needs the Discord app running on this computer, with **Share your detected activities with others** on in its
    Activity Privacy settings. Discord started after the game is found within 15 seconds. Discord takes five changes in
    twenty seconds: when the songs change faster, the last one shows a little later.
  * On Linux the mod looks for Discord where its app, its Flatpak and its Snap listen: in the session's runtime folder
    (`$XDG_RUNTIME_DIR`), or without one in the temporary folder, as Discord's own library does.
  * The title and the artist are read from the song's archive. A song whose archive isn't found, or whose names
    can't be read from it, shows by its key, and is looked for again every 30 seconds while it plays.
  * `DiscordRichPresence`, `[Mod Settings] DiscordApplicationID` (empty: the mods' own Discord application, "RS
    Re-ARMed"; another application's ID shows that one's name and its art asset `logo`)

* **Seven-String Guitar** (not in RSMods)
  * For 7- and 8-string charts, such as DotCharter's or RS Extended Range's: the guitar gets a seventh string, a low B,
    and with an eighth, a low F#, and the chart plays on them. Their lanes and strings have their own colors; their
    notes and chords, with their techniques and chord frames, are drawn, detected and scored; the fret grid, the
    highway floor and the fret bars span all the strings; the tuner starts on the lowest one; the chord book's
    diagrams get a seventh row; the tunings have their names (B STANDARD 7STR, F# STANDARD 8STR) in the song list, on
    the song's page and in the tuner; and the guitar has a seven- or eight-peg headstock. Six-string songs play as the
    game has them.
  * Bass with five or six strings (a low B, and a high C): the bass gets the extra strings, in the same places, with
    its own tuning names, tuner, scoring and headstock. A four-string bass is the game's own. In local co-op the
    guitar and the bass each have their own arrangement's strings: a guitar with 7 and a bass with 5 play together,
    each with their own notes, tuner and scoring. The bass's low B has the grey of the seventh string and a six-string
    bass's high C the green of a guitar's B string (`bass_high_c_b`), in its tuner before the song too; with a guitar
    in the song (co-op) the bass's notes and strings get them per player, and the guitar keeps its own B string's
    color. In Emulated Bass (a bass arrangement played on a guitar) the colors are the bass's too, while the extra
    strings are scored only on a bass. The low B and the high C bend like the E and the G next to them, and the finger
    markers' barres go by the bass's strings' order (the low B lowest) at its own string gap.
  * Native charts: RS Extended Range's native N-string format (`*_rsxr_p.psarc`, a plain PSARC with the magic `PSXR`;
    manifests with `"ExtendedRange"` and a positional `Tuning`; charts whose body starts `SNXR`) is read: while the
    game loads a package, its manifests and its charts are translated to the form the unit reads. Plain Packages comes
    on with it (a native package is a plain archive), whatever its own switch says. It needs the RS Re-ARMed mid
    points `seven_native_psarc`, `seven_native_json` and `seven_native_sng`; without them native packages aren't
    listed. The mods' own readers (song lists, the key finder, Extended Range, Tone Host, Song Stems) read them too, and
    the form Song Bridge serves a native package in (its table and charts encrypted). On the Mac the game lists
    `*_m.psarc` only, so a native package needs that name there.
  * Extended tones: a chart whose manifest names more tones than the game's five (Base, A to D), up to
    `Tone_E` to `Tone_Z`, changes to them where its tone changes say so. For such an arrangement the mod plays every
    change itself, the stock four too, through the game's own tone apply, and again where the game sets the tone
    anew (a seek, the pause menu's tuner); a profile's custom tone for a slot (`LAS_ToneCustomData_ToneE`..) takes its
    place as it does for A to D. Arrangements with only the stock tones are left to the game. A port of RS Extended
    Range's tones (1.0.0-beta.7); its Tone Plan editor isn't here. It needs RS Re-ARMed 1.22.0 (its mid points
    `seven_tone_*`, and in Learn & Play the call `rc_call_name_regs`); with an older one the part stays off and the
    log says so. Tone Host follows A to D only. Run in the game tests on both editions (2026-12-03, `tones`): a
    made-up Lead naming Tone_A to Tone_F, with eight changes among them: Tone_E and Tone_F registered, every change
    applied in order, and Tone_E applied again after the pause menu's tuner. Not checked yet: hearing it with a
    guitar, a profile's custom tone for E to Z, and a second player in co-op.
  * `SevenString`, `[Seven String]` `string6_N` and `string6_CB` (the low B's color, normal and colorblind; empty: light
    grey), `string7_N` and `string7_CB` (the eighth string's, empty: pink, FF66CC; upstream's `string7_color`),
    `ExtendedRangeColor` (on: with Extended Range Support on, its low string color), `ChordWideMisses`
    (2; 0 to 2: how many notes a chord of 7 or 8 may miss and still count), `TuningNames` (on), `TuningNamePrefix`
    (empty), `TuningNameSuffix` (7Str), `Headstock7` (on), `Headstock7Wood` (0.6; 0.05 to 1, its wood's brightness).
    After rs7string's `[neck]`, `[chords]` and `[tuner]`: `spacing_guitar7`, `spacing_guitar8`, `spacing_bass5` and
    `spacing_bass6` (empty or 0: the game's spacing; 0.5 to 4.0: how far apart the strings are on the neck, and the
    headstock's pegs), `string7_line` (1; 0: the added strings of every extended instrument aren't drawn, their lanes,
    notes and detection stay, and they're kept out of the sections' dimming; read at the start), `diagrams7` (1: the chord book's
    seventh row; read at the start), `lowrange` (1: the tuner hears the lowest string of an extended guitar or bass, and
    no wrong-instrument warning in 7-string Drop A, A Standard and G Standard), `bass_high_c_b` (1: a six-string bass's
    high C in a guitar's B string color, green unless RSMods changes it; 0: the high e's purple, as before 0.21). Other
    values than those are logged, and the key takes its default.
    The app's Seven-String page sets them. The colors, `bass_high_c_b` and `lowrange` change while the game runs (the file is read
    again every half second), a spacing with the next instrument the game builds (a song for another instrument or
    string count), the switch, `string7_line`, `diagrams7` and the headstock's keys from the next start.
  * A port of [rs7string](https://github.com/SomeeName/rs-extended-range) by SomeeName, which patches the running
    Windows game. Here the same changes are built into RS Re-ARMed as edits and mid points, and the library switches
    them on when the game starts: in Learn & Play from RS Re-ARMed 1.12.0, on the Mac from 1.13.0. The chord diagrams
    and the headstock are built at each start from your own game files by rs7string's recipes and programs
    (`data/rs7string`, checked against their hashes); the three rebuilt menu files go in the game folder's `Update`
    folder (`rearmed-mods-<name>.gfx`).
  * Checked in Learn & Play with DotCharter's Ave Mujica chart: seven strings, chord frames over the low B, and
    B STANDARD 7STR in the song list, on the song's page and in the tuner; a six-string song plays as before. Played with
    a guitar (2026-11-09): it works, with the song's chord diagrams and the seven-peg headstock shown.
  * On the Mac: seen in scripted runs (2026-11-10) with the same chart as a Mac archive, its tuner and pause-menu pages,
    a six-string song and the chart again in one run, and a bass arrangement, with no fault: seven strings, the low B's
    lane and notes, chord frames over the low B, the seven-peg headstock, B STANDARD 7STR in the tuner. Played with a
    guitar the same day: it works; the tuner's reading of the low B and a seven-row chord diagram were not checked
    one by one. A chart published for Windows (`_p.psarc`) has to be converted to a Mac archive (`_m.psarc`:
    the song files' and audio's folders, and a stock package's song files encrypted with the Mac's key) before the Mac
    game lists it; RS Re-ARMed and these mods have no converter for that. A native package keeps its charts plain
    (`_rsxr_m.psarc`, the magic `PSXR` kept): rocksmithconvert 3.1.0 converts one so.
  * Different: all or nothing, as in rs7string: a part that can't start leaves the guitar with six strings, and the log
    says why. rs7string's switches for its other code paths aren't here; its defaults are the behaviour. On the Mac the
    game's list of a chord's expected notes keeps six entries, where Learn & Play's holds eight: a chord of seven or eight
    notes is judged by the mod's own chord detection in both. As upstream's (its LowChord), a chord of two or three
    notes with one below E1 is judged by the mod's detection on every song, its lowest note also heard on its octave:
    that includes a stock bass's double stops on a low string tuned below E (Drop D, Drop C).
  * Checked in Learn & Play in scripted runs (2026-11-26) with a native chart (`_rsxr_p.psarc`: a 7-string Lead, a
    5-string Bass): listed, B STANDARD 7STR, the chart converted as it loads and played on seven strings with the
    seven-peg headstock, the tuner on the low B, chord frames over the low B and the fret range glow over all
    strings, no fault.
  * Played (2026-11-27): the native Nickelback chart's 7-string Lead on the Mac too, and an 8-string native chart
    (F# STANDARD 8STR, its Lead) on eight strings in Learn & Play (scripted) and on the Mac, with no fault.
  * Run in the game tests (`tests/game`, both editions, a test input in place of a guitar, 2026-11-27): the 7- and
    8-string Leads and two 5-string Basses (B standard, and drop A) built, tuned, converted and heard down to their
    lowest string, `string7_line = 0`, and a song of seven arrangements (its list scrolls, the last one plays).
  * Not checked in the game yet: a six-string bass (no chart was at hand), local co-op with two inputs, and the
    spacing keys' look. Each part that needs a mid point or edit an older RS Re-ARMed lacks stays off alone, and the
    log names the point.
  * Known limits, as upstream's: in co-op with a guitar and a bass, the bass's low B's glow, fret wires, scale markers
    and chord diagram dots use the guitar's B color, and the high C's its high e color (only notes and strings are per
    player; on the Mac the chord diagram follows the first player's instrument); a rare wrong tail color on a six-string bass
    in Riff Repeater; co-op setups made back to back within five seconds. Not upstream's: with a guitar `spacing_*`, a
    barre marker of up to six strings keeps the stock length. Parts the Mac can't have are named in the log (`unsupported` in
    RS Re-ARMed's `mids.map`).
  * Songs with more than five arrangements: not this unit's, but RS Re-ARMed's own fix (`RS_MODS_ARRANGEMENTS`): the
    Learn a Song page of the original game crashes on them; with the fix its other arrangements scroll, four at a
    time (the arrow keys and the mouse wheel; the first and last entry say how many are out of sight), and the co-op
    page's list shows eight and scrolls the same way. Page Up and Page Down don't scroll. Not played yet.
* **Plain Packages** (not in RSMods)
  * Unencrypted song archives, as DotCharter writes its 7-string charts, load as the encrypted ones do: an archive
    whose table of contents isn't encrypted, and song files that are compressed but not encrypted. Other archives and
    song files load as before.
  * `PlainPackages`, from the next start
  * After rs7string's plain archive loading: in Learn & Play from RS Re-ARMed 1.12.0, on the Mac from 1.13.0. A plain song file has no signature: RS Re-ARMed skips the check (unless `RS_MODS_BYPASS=0`). Checked in Learn &
    Play with an unencrypted copy of the Ave Mujica chart, which plays as the encrypted one does. On the Mac it is on in
    the runs above, which loaded an encrypted Mac copy of the chart; an unencrypted Mac archive hasn't been run yet. The
    Mac game reads Mac archives only, so a Windows one has to be converted first (see Seven-String Guitar).
  * Off, an unencrypted archive may stop the game once a profile is chosen (as in rs7string's tests).

The hiding mods (loft, headstock, skyline, lyrics, frets, inlays, lane markers) find what they hide in the game's
memory after each scene loads. It takes a second or two after a song starts.

## Not on macOS yet

From RSMods, not ported yet. It needs a hook point of RS Re-ARMed that it doesn't have yet:

- The extra song lists in Non-Stop Play: RSMods lets it offer every song list a profile has, not only the first six.
  Its menu has eight places and its song pool eight cases, fixed inside two larger functions, which no hook point
  reaches. (The lists themselves are added by [More Song Lists](#more-song-lists); the rest of the game shows them.)

Not planned: what only exists on Windows or is about particular hardware (Twitch and Crowd Control integrations, the
Oculus crash fix, ASIO, the in-game settings menu, controllers, ultrawide screens (RS Re-ARMed draws any screen shape),
Fast Song Scan and Fast Profile Load/Save (fixes for the Windows game's loading), Auto Tune For Song (MIDI pedals)).

Alternative Sample Rates isn't needed: it lets the Windows game play on a device without 48 kHz. On the Mac the game
asks the output device for 48 kHz, and when it can't, Core Audio converts. Its guitar input still needs an input
that runs at 48 kHz, as on Windows. In Learn & Play, RS Re-ARMed's audio layer converts both ways.

## Built into RS Re-ARMed

These RSMods features need no mod, as RS Re-ARMed has them itself, on the Mac's two editions and on Linux, with no
change to your game files:

- **Fast Load**: the game starts with no intro screens.
- **Enumerate**: ENUMERATE in the main menu, in place of SHOP, adds new songs with no restart.
- **Exit Game**: EXIT GAME in the main menu, in place of UPLAY. From RS Re-ARMed 1.9.0, with **Refresh
  Game Files** after updating.
- **Direct Connect Mode**: DIRECT CONNECT in the INPUT setting and on the cable screen, for any audio interface.

## How it works

RSMods on Windows patches the 32-bit Windows executable at fixed addresses and changes Direct3D 9 draws. On the Mac, RS
Re-ARMed has no original machine code at run time: the game is translated to C and compiled for arm64. Its Linux edition
runs the Mac game's own x86-64 code as it is, and gives mods the same ways in, by the same names. So
rearmed-mods works from what RS Re-ARMed gives mods, and has no address of a game, which is why one file runs on both
of the Mac's editions, and the same sources, built as `rearmed-mods.so`, on Linux:

- **Hook points**, by name: the library runs code before and after some game functions (each frame, key events, Wwise
  audio events, the game's focus, the camera frustum, the Riff Repeater speed conversion, the two-cable check, the tone
  change, a song list's name, the opening of a game file).
- **The game's own functions and data**, by name: Wwise for speed, volume, seeking and the song position, the UI manager
  for the current menu, the DLC coordinator for enumeration, the color manager for string colors, the game's allocator
  and string destructor for the song list titles.
- **Hiding parts of the picture**: the game's Gamebryo scene objects and render steps are found by name in memory (from
  their run-time type information) and culled, collapsed or switched off.
- **The overlay API** for text on screen and reading the frame, and **the render API** for note and highway colors.
- **The game's files**, where RSMods reads the game's memory: a song's tunings from its archive (Extended Range), the
  profile list from `LocalProfiles.json` (`ProfileToLoad`), both decrypted with the game's own keys, found by name;
  and, where RSMods' app edits a profile, the profiles' song lists (More Song Lists), written back as the game writes
  them.
- **A value in the game's image**, found by what it is: the Non-Stop Play countdown's 10.99 seconds.
- **The game's archives, given again**: for Custom Tunings and the default tones the library writes its own
  `cache7.7z` and `cache4.7z` (in `rearmed-mods/` in the game folder, in Learn & Play in `Update/`) from the game's, with
  the files they change, and gives them to the game when it opens those archives. `cache.psarc` isn't changed.
- macOS APIs where Windows ones were used: Core Audio (input volume), ImageIO (screenshots), Core Image (Sunlight), AppKit
  (the window on another screen). On Linux, `linux/` has what the library takes from macOS: FreeType and zlib for the
  text and the screenshots, RS Re-ARMed's own Core Audio layer, its picture grade for Sunlight, and `rs_window_screen` for the
  window's screen.

More in [docs/how-it-works.md](docs/how-it-works.md).

## Troubleshooting

Logging: before starting the game, `launchctl setenv RS_MODS_LOG 1` (and `launchctl unsetenv RS_MODS_LOG` to stop).
The mods then write what they do to `~/Library/Application Support/RS Re-ARMed/logs/last-run.log`: menus, song
keys, key presses, what each mod changes.

`RS_LOAD_MODS=0` (with `launchctl setenv`) starts RS Re-ARMed without any mods.

On Linux, `RS_MODS_LOG=1` in `~/.local/share/rs-rearmed/options.env`, or in the environment the game starts with, does
the same, and the lines go to `~/.local/share/rs-rearmed/logs/last-run.log`; for Learn & Play, in
`learn-play/options.env`, to `learn-play/logs/last-run.log`. `RS_LOAD_MODS=0`, in `options.env` or in
the environment (in RS Re-ARMed's **Settings and switches**: **Load mods at startup** off), starts the game without
mods.

For finding what a mod should hook or hide. None of these are in the app; all are off unless set by hand:

| Setting | What it does |
|---|---|
| `[Keybinds] SceneDumpKey` | Writes every scene object and render step, with its class and name, to `scene-dump.txt` in the game folder. |
| `[Toggle Switches] HideNodes` | Scene objects to hide, comma separated (`name*` matches a prefix). |
| `[Toggle Switches] HideSteps` | Render steps to switch off, comma separated. |
| `[Keybinds] HideNodesKey` | Turns `HideNodes` and `HideSteps` off and on. |
| `[Mod Settings] LoftExtraFar` | Camera far planes the loft cuts besides 10000, comma separated. |

## Building and developing

```
build.sh                 builds build/rearmed-mods.dylib (--install: into RS Re-ARMed's mods folders)
linux/build.sh           builds build/linux/rearmed-mods.so, for RS Re-ARMed on Linux (--install: into its mods folders)
VERSION                  the library's and the app's version
src/rsmods.c, .h         the core: hooks, game state, Wwise calls, the mod list
src/rsmods_ini.c         RSMods.ini (defaults, key names)
src/rsmods_overlay.c     text over the game
src/rsmods_scene.c       the scene graph and render steps: finding and hiding by name, the dump
src/rsmods_tuning.c, .h  PSARC archives, the manifests' tunings, the Extended Range rule (no game: tested as is)
src/rsmods_files.c, .h   files as the game finds them: RS Re-ARMed's file layer, with the archives another mod serves
src/rsmods_game_note.c   the note the game hears, from its pitch detection
src/rsmods_note_stats.c  the player's note counts and the grey-note time
src/rsmods_profiles.c    the save folder and LocalProfiles.json
src/rsmods_7z.c, .h      the 7z archives of cache.psarc and their LZMA: read a file, write one again with files changed
src/rsmods_cache.c, .h   Custom Tunings' and the default tones' edits of the game's files, a profile's tones
src/mod_cache.c          the archives the game is given for those two
src/mod_*.c              one file per mod
src/seven*.c, seven.h    Seven-String Guitar's parts (mod_seven_string.c turns them on)
src/stems_mix.h          Song Stems' mix of a block, and which .wem a song's bank plays (no game: tested as is)
src/stems_index.c, .h    Song Stems' way from a song to its archive and its .wem (no game: tested as is)
src/song_info.c, .h      a song's title and artist from its archive's manifest (no game: tested as is)
src/song_plan.c, .h      a manifest's tone slots as Tone Host sends a tone (no game: tested as is)
src/discord_ipc.c, .h    Discord Rich Presence's activity and its connection to Discord (no game: tested as is)
pitch/                   the shifter behind Pitch Shifter (splice_shift.c, in the library; no game: tested as is),
                         its bench, and an earlier design
data/rs7string/          rs7string's chord diagram recipes and headstock programs (MIT), compiled into the library
tests/, test.sh          the library's tests, and the script that runs them and the app's
include/rs-rearmed/      RS Re-ARMed's runtime headers (MIT)
gui/                     Re-ARMed Mods.app: settings and installer (SwiftUI); build-app.sh --zip makes the release
linux/                   the Linux edition (linux/README.md): what the library takes from macOS, in Linux's terms;
                         gui/, the settings app in Python and GTK; appimage.sh and container-build.sh, the AppImage
tonehost/                rs-tonehost: the add-on that hosts your own plug-in, and its Helix Native setup
stems/                   rs-stems: the add-on that takes a part out of a song (Song Stems), and how its model is made
docs/how-it-works.md     how the library works with RS Re-ARMed
.github/workflows/       release.yml: builds the app and the AppImage and makes a release (see Releases); tests.yml:
                         runs the tests on every push and pull request (see Tests)
```

A mod is an `rsm_mod` (`rsmods.h`): a tick each frame, key events, song changes, Wwise event filtering. Key events don't
reach the mods while the player types: in a text entry dialog, or in the song search, until Esc or another screen
(`typing` in `rsmods.c`). Add a mod to `MODS` in `rsmods.c`, its defaults to `DEFAULT_INI` and `DEFAULTS` in
`rsmods_ini.c`, and to the settings app's `gui/Sources/RSModsMac/Catalog.swift`, and the same to the Linux app's copy of
it, `linux/gui/catalog.py` (its settings, if it has any, in `linux/gui/app.py` as in `ModSettings.swift`):
`linux/gui/test_gui.py` holds the two apps' lists together and fails until they match. A mod Linux can't have goes in
`NOT_ON_LINUX` in `linux/gui/catalog.py`, so that its row says so, and its own source keeps it off on Linux (as
`src/mod_song_stems.c` does with `#ifdef __APPLE__`). A mod that needs a new hook point needs it
in RS Re-ARMed's `tools/targets/names/hooks.list` and a new RS Re-ARMed release. So does a new function, global or field:
a name in `tools/targets/names`, and an entry in each game's table.

The library has no address or offset of a game, so the same file runs on both (`rc_mod.h`): `rsm_hook("name", ...)` for a
hook point, `OV_GUEST(name, ...)` for a call, `RC_OFF(name)` for a field, `rc_mod_ptr` for a pointer in the game's memory,
whose size differs, and memory from `rc_guest_alloc` for what a game function reads or fills. What a game lacks is logged
and its mod stays off.

### Tests

```bash
./test.sh
```

runs the library's tests (`tests/`: `RSMods.ini`, a value written into one whose last line has no line end, key names,
the color maths, Sunlight's colors, archives and tunings made
in the test with a key of its own, the profile list and the backups, the song list titles put in the game's strings, with
either game's pointers, LZMA and a 7z archive made by liblzma (`tests/make_7z_vectors.py` makes them again) and written
again, archives laid out in the test for a folder without a file and counts the reader refuses, the tuning,
localization and tone edits, a tone key the file has many times, Song Stems' index of the song archives with one that
only a file provider serves, through RS Re-ARMed's own `rc_file.c`, and without the file layer, a song's names from
a manifest and from an archive, Discord's activity and a conversation with a socket that answers as Discord does,
the shifter behind Pitch Shifter: that it shifts by what it is asked, down, up (a high note a long way up too), by the part of a semitone an A of 428 Hz is, and from one to the other just after a note
started, takes its lag back at a hammered-on note from a quiet guitar as from a loud one, keeps a high note's lag within
a few periods when it is alone and not when a quieter note rings under it, lets a note that has stopped be over
and a gap after a note stay a gap, makes no step at a note's start, the shift Pitch Shifter chooses for a song from its
tuning, its cents and the guitar's own tuning (drop and open tunings, a bass, which arrangement), a manifest's tones for Tone Host's plan of a song, where a value goes in a preset for a plug-in's engine,
the guitar Tone Host measures a tone's loudness with and its meter,
the move of a Tone Host config into a profile, and Seven-String Guitar's pure parts for 7- and 8-string guitars and
5- and 6-string basses with a stock 6/4-string control: the native format's converters (charts, manifests, packages),
the songs' notes and tunings read from them, the instrument model and settings, the tuner's count and edges, the string
spacing, the chord frame and barre fits, the colours and the headstocks; `tests/test_seven_fixtures.c` reads the two
real RS Extended Range packages, a 7-string Lead with a 5-string Bass and an 8-string Lead, from `$RSXR_FIXTURES` or
`~/Downloads` and skips them when they aren't there) and the app's
(`gui/Tests`: settings, a section that is a list, install and update for both editions, the app's profile backups,
Tone Host's interface, profiles and install). None needs the game. They also check the app against `src/rsmods_ini.c`: the same defaults,
the same key names, and no two actions on one default key. A mod's work in the game is checked by playing it.
`linux/gui/test_gui.py`, run on either system, holds the Linux settings app to the Mac app's sources, and runs the Mac
app's tests of the settings file, the store, the library and the backups on its modules; its window tests need GTK 3
and a display. On Linux `./test.sh` builds the library's tests with what `linux/` has in macOS's place, and runs that
code's own test (`linux/test_compat.c`); those that need the Mac are left out (`test.sh` names them).
`linux/container-build.sh --test` runs them in the container the AppImage is built in. On GitHub the workflow
[`tests.yml`](.github/workflows/tests.yml) runs both, `./test.sh` on macOS and `linux/container-build.sh --test`, on
every push of a branch and every pull request from a fork, and keeps the run's AppImage for a week.
`stems/test.sh` has `rs-stems`' own tests, which need game data and the model ([`stems/README.md`](stems/README.md)).

### Files from elsewhere

A custom song is somebody else's file, and the library and its helpers read several kinds of them. What reads one checks
every size and offset against the data it has before it uses it, and refuses the file, with a line in the log, when one
doesn't fit; the game then goes on as without the mod:

- `src/rsmods_tuning.c`: a song's archive (PSARC), for Extended Range's tunings and Song Stems' audio.
- `src/song_info.c`: a manifest's names, for Discord Rich Presence. A name longer than its field is cut at a whole
  character, and goes to Discord as a JSON string (`src/discord_ipc.c`), at most 128 characters.
- `src/seven_chords.c`: the RS7X block of a 7-string chart.
- `stems/wwise_vorbis.c`: a song's `.wem`, in `rs-stems`, a process of its own. A header that names an offset past the
  data, a sample rate outside 8 to 192 kHz, or more frames than its packets can hold (or than 2^28) is refused before
  any memory is taken for it.
- `src/rsmods_7z.c`, `src/rsmods_cache.c`, `src/rsmods_profiles.c`: the game's own `cache.psarc` and your profiles.
- A song's key goes into file names (the score screenshots) only without `/` and `:`.

`rs-stems` is started with none of the game's open files and without a test's key injector in its environment
(`helper_env` in `src/mod_song_stems.c`). A new reader of such a file is to keep to the same rule; a damaged file is
the test for it (`tests/test_7z.c` has archives the reader refuses).

### Releases

A release is made on GitHub by the workflow [`release.yml`](.github/workflows/release.yml), which only an admin of the
repository can run; for anyone else its first job stops the run. `main` takes changes from admins only, so a change from
anyone else comes as a pull request from a fork.

1. Put the new number in `VERSION`, in a commit of its own ("Version X.Y.Z"), and push it to `main` with whatever the
   README needs for the version.
2. For notes of your own, commit them as `docs/release-notes/X.Y.Z.md`. Without the file the release gets GitHub's list
   of the changes since the last version.
3. On GitHub, open **Actions > Release > Run workflow**, on `main`, and choose a mode:
   - `build`: only the zip and the AppImage, as artifacts of the run. Nothing is tagged or released.
   - `draft` (the default): the tag and a draft release, which nobody else sees.
   - `publish`: the tag and the release, at once.
4. After `draft`, look at the release on the [Releases](https://github.com/glebb/rearmed-mods/releases) page, edit its
   notes there if they need it, and publish it.

The run builds the two editions side by side. On macOS it does `./test.sh` and `gui/build-app.sh --zip`, and checks
that the app has the library, `rs-stems` with its model and Tone Host. On Linux it does `linux/container-build.sh
--test` (`./test.sh`, then the library and the AppImage, in a container of Ubuntu 22.04), and checks that the AppImage
has the library and that it asks for no newer C library than Ubuntu 22.04's. When both have built, it makes the
annotated tag `vX.Y.Z` and the release "rearmed-mods X.Y.Z" with `Re-ARMed-Mods-X.Y.Z.zip` and
`Re-ARMed_Mods-X.Y.Z-x86_64.AppImage` as its assets. It stops when there is a release of that version already. A run
that failed after it made the tag can be run again, as long as `main` hasn't moved. It builds with the Xcode the
releases made by hand were built with, 27.2, on GitHub's `xcode-27` image, and its log says which tools it had.

Song Stems' model isn't in the repository. The workflow takes it, compiled, from the release
[`stems-model`](https://github.com/glebb/rearmed-mods/releases/tag/stems-model) and checks it against a checksum in the
workflow file. For a new model, replace `htdemucs_6s.mlmodelc.zip` there (the `.mlmodelc` folder, zipped) and put its
SHA-256 in `STEMS_MODEL_SHA256`. A release build made by hand takes the model from `RS_STEMS_MODEL`
([`stems/README.md`](stems/README.md)). The Linux build needs no model: Song Stems isn't on Linux yet.

## Credits

- [RSMods](https://github.com/Lovrom8/RSMods) by LovroM8 and Ffio1, with ZagatoZee, Kokolihapihvi, L0fka and
  everyone who contributed: the features, their design, the settings and the default keys.
- [RS Re-ARMed](https://github.com/bbelgg/rs-rearmed): the Mac build these mods run in, and its runtime headers in
  `include/rs-rearmed` (MIT).
- [RS Extended Range](https://github.com/SomeeName/rs-extended-range) (formerly rs7string) by SomeeName (MIT):
  Seven-String Guitar and Plain Packages, their design, and the chord diagram recipes and headstock programs in
  `data/rs7string`.
- [Demucs](https://github.com/facebookresearch/demucs) by Alexandre Défossez, Meta AI (MIT): Song Stems' separation, its
  model `htdemucs_6s` and the network `stems/convert` rewrites for the Neural Engine.
- [RocksmithAudioBridge](https://github.com/Cheesewizard/RocksmithAudioBridge) by Cheesewizard (MIT): the idea of
  Pitch Shifter is from its Drop Pedal, as is the shift that follows each song's tuning from the guitar's own
  (`PitchShifterAuto`), and its shifter was the benchmark ours was tested against. No code of it is here.
- [Guitar-TECHS](https://zenodo.org/records/14963133) (CC BY 4.0): the recorded guitar the shifter behind Pitch
  Shifter was measured on. Not in this repository.

## License

[MIT](LICENSE), for this project's own code. `include/rs-rearmed` is RS Re-ARMed's, and `data/rs7string` rs7string's,
each under its own MIT license. RSMods has no
license file, and this license gives no rights to RSMods itself.
