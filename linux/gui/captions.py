"""The small print under a mod's settings: the Mac app's own words (ModSettings.swift), which test_gui.py checks
them against, and Linux's where the Mac's name a Mac."""

CAMERA = "In a song the keys change these; Control + a key goes the other way."
NASHVILLE = ("The key is a guess from the song's notes: right for most songs, but one with a ♭VII may come out a fourth "
             "up. The Nashville Numbers key gives a song the next likely key, and the game keeps it for that song; Control + "
             "the key goes back to the guess.")
EXTENDED_RANGE = ("In a song tuned this low, and in its tuner. The tuning is read from the song's archive. The Toggle Extended "
                  "Range key turns it on or off for a song.")
PROFILE_LOAD = ("At startup, the game goes into this profile, by its name in the game; left empty, into the last used one (the "
                "top of the profile list).")
PITCH_AUTO = ("0 is a guitar in E (a bass too), -1 one in E flat. The shift and the A are set when a song's preview plays, so "
              "the tuner before the song already hears them; the keys still change them for that song. A drop or open tuning "
              "counts as the tuning most of its strings are in: its other strings still need retuning.")
PITCH = ("-1 is E flat on a guitar in E, -2 is D. Above 0 shifts up, which is a little slower to follow your playing. For a "
         "song off concert pitch, set the A it is tuned to: 428 for E Standard A428 (440 is none). The keys change the shift "
         "by a semitone while you play, Control with a key changes the A by a hertz, and a key without Control goes back to "
         "the nearest semitone. With Your Own Plug-in on, its sound is shifted too.")
BACKUPS = ("In Profile_AutoBackups in the game folder: one when this app opens, and while the game runs one every 10 minutes "
           "when the profiles changed (the last hour, 6 hourly, 4 quarter-daily and 30 daily are kept). To restore one, quit "
           "the game and copy its files back into the save folder (howto.txt says where).")
GUITAR_SPEAK = ("In the menus, each new note you play presses the key set to it (E3, the low E's 12th fret, is 52). Off in "
                "songs, lessons and calibration. The notes are the ones the game hears; needs RS Re-ARMed 1.11.0.")
MORE_SONG_LISTS = ("When the game starts, each of your profiles gets this many song lists: empty ones after the last, or with a "
                   "lower number the last ones go while they are empty (a list with songs stays: take its songs out in the "
                   "game first). Learn a Song and the song list editor show them; Non-Stop Play offers the first six.")
SONG_LIST_TITLES = ("The names the game's menus give your song lists: such as Learn a Song's song list filter and Non-Stop "
                    "Play's choice of list. A list left empty keeps the game's name. Lists 7 to 20 are in a profile when More "
                    "Song Lists (or RSMods' app on Windows) added them. Needs RS Re-ARMed 1.11.0.")
TUNINGS = ("The name the game shows for a song's arrangement in that tuning, where it showed CUSTOM TUNING: in the song "
           "lists, the song's details and the tuner. Each string is its semitones from E standard, low E first: B Standard is "
           "-5 on all six. A tuning with the same strings as one of the game's own takes its place. From the game's next "
           "start.")
TONES_NONE = "No saved tones are listed yet: the list is made from your profiles when the game starts with the mods. "
TONES = ("A tone you saved in one of your profiles (the tone designer's Save) for each of the game's: Rhythm, Lead and Bass "
         "are the tones on slot 1 of the tone stick when the game loads up. A tone saved since the game last started is "
         "listed after its next start. From the game's next start.")
SEVEN_STRING = ("For 7- and 8-string charts, such as DotCharter's, and 5- and 6-string bass: the extra strings, their notes "
                "and chords, the fret grid, tuner, chord diagrams and headstock, after RS Extended Range (rs7string). "
                "Six-string songs and four-string bass stay as the game has them. Colors and the tuner switch change while the "
                "game runs, a spacing with the next instrument the game builds; the rest from the next start. Native packages "
                "(_rsxr_p.psarc) switch Plain Packages on themselves; DotCharter's older unencrypted charts need it on.")
KEYBINDINGS_AUDIO = ("Each volume key raises its channel; Control + the key lowers it. Hold the mixer key to see every "
                     "channel.")

INPUT_VOLUME = ("17% is the game's default. The device can be part of its name, e.g. Rocksmith. Several devices: separate "
                "them with ;, each optionally with its own percent (Rocksmith; OBS = 100).")
# (The Mac's ends "Needs the Metal renderer.": Linux's shell grades the picture itself.)
SUNLIGHT = "The sunlight key goes through these in the game. In a song the venue goes too."
HIGHWAY = "A color left at Game's stays the game's. Numbered and unnumbered lanes go together: set both."

# Every one of the Mac's
STEMS_NOT_INSTALLED = "Until it is, the songs stay as they are. Installing the mods installs it too, when this app carries it."
MACS = (CAMERA, NASHVILLE, EXTENDED_RANGE, PROFILE_LOAD, PITCH_AUTO, PITCH, BACKUPS, GUITAR_SPEAK, MORE_SONG_LISTS,
        SONG_LIST_TITLES, TUNINGS, TONES_NONE, TONES, SEVEN_STRING, INPUT_VOLUME, SUNLIGHT, HIGHWAY, STEMS_NOT_INSTALLED)

# Linux's own
# Song Stems installed: the Mac's, but for how soon a song is ready (on the CPU, not a few seconds before it starts)
STEMS = ("0% takes the part out, 100% is the song as it is. A bass tone takes out the bass, any other tone the guitar. "
         "The level is also a line of the volume mixer in the game, with its own key, and stays for the next songs. Each "
         "song is separated once, the first time you play it, and kept: on the CPU that takes a few minutes, and until "
         "a stretch of the song is ready it plays as it is. The songs you play most stay when the space runs out.")
# Song Stems on a GPU: what Set Up GPU (the helper's gpu.sh) does for CUDA and for Vulkan, and where there is none
STEMS_GPU = ("Set Up GPU uses CUDA 13 (or 12.8 or later) and cuDNN 9 from your distribution, and downloads ONNX Runtime's "
             "GPU package into Song Stems' folder (250 to 470 MB). Without them it says how to install them, or downloads "
             "NVIDIA's own copies there instead (1.3 to 1.9 GB), with nothing installed on the system.")
STEMS_GPU_VULKAN = ("Set Up GPU downloads ONNX Runtime's WebGPU plugin (7 MB) into Song Stems' folder and uses your "
                    "system's Vulkan drivers; without them, it says what to install. A graphics card separates beside "
                    "the game. A GPU built into the processor separates only while the game draws with another, as "
                    "sharing it slows the game.")
STEMS_NO_GPU = ("Songs separate on the CPU, as no GPU was found. An NVIDIA GPU (GTX 10 or later) with its driver, or an "
                "AMD or Intel GPU with Vulkan, can be set up here.")
SECONDARY_MONITOR = ("The screen's top left corner, from the top left of the main screen, in the desktop's pixels. When the "
                     "game starts, full screen goes to that screen. A window moves there too on X11; on Wayland the desktop "
                     "places windows itself.")
