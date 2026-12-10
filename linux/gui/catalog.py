"""What the app shows: the mods of the library, on the pages of the Mac app, with its labels and words.

This is the Mac app's Catalog.swift (gui/Sources/RSModsMac) as Python data: the same mods in the same order, the
same pages, keys and defaults. test_gui.py holds each list to the Swift source, so a mod added there is missed here
by a failing test, not by a player. What is Linux's own is at the end: the mods the Linux library has not got yet,
and the words that name a Mac.
"""

# The sections of RSMods.ini
SECTIONS = {'toggles': 'Toggle Switches',
 'settings': 'Mod Settings',
 'keybinds': 'Keybinds',
 'audioKeybinds': 'Audio Keybindings',
 'stringColors': 'String Colors',
 'highwayColors': 'Highway Colors',
 'guitarSpeak': 'Guitar Speak',
 'guiSettings': 'GUI Settings',
 'songListTitles': 'SongListTitles',
 'customTunings': 'Custom Tunings',
 'defaultTones': 'Default Tones',
 'sevenString': 'Seven String'}
TOGGLES = SECTIONS["toggles"]
SETTINGS = SECTIONS["settings"]
KEYBINDS = SECTIONS["keybinds"]
AUDIO_KEYBINDS_SECTION = SECTIONS["audioKeybinds"]
STRING_COLORS = SECTIONS["stringColors"]
HIGHWAY_COLORS_SECTION = SECTIONS["highwayColors"]
GUITAR_SPEAK = SECTIONS["guitarSpeak"]
GUI_SETTINGS = SECTIONS["guiSettings"]
SONG_LIST_TITLES = SECTIONS["songListTitles"]
CUSTOM_TUNINGS = SECTIONS["customTunings"]
DEFAULT_TONES = SECTIONS["defaultTones"]
SEVEN_STRING = SECTIONS["sevenString"]

# The mods: (label, key, help, a note under it or None, its section), in the Windows GUI's order
MODS = [('Toggle Loft',
  'ToggleLoft',
  'The venue behind the note highway goes black, e.g. to key it out in OBS.',
  None,
  'Toggle Switches'),
 ('Show Song Timer', 'ShowSongTimer', 'The song position at the top right of the screen.', None, 'Toggle Switches'),
 ('Force Enumeration',
  'ForceReEnumeration',
  'The game finds songs you added without a restart: with a key or automatically.',
  None,
  'Toggle Switches'),
 ('Remove Headstock', 'Headstock', "Hides the guitar's headstock and tuning pegs.", None, 'Toggle Switches'),
 ('Remove Skyline',
  'Skyline',
  'Hides the phrase bars (dynamic difficulty) at the top of the screen.',
  None,
  'Toggle Switches'),
 ('Autoload Last Used Profile',
  'ForceProfileLoad',
  'Goes straight into the last used profile at startup.',
  None,
  'Toggle Switches'),
 ('Allow Rewinding',
  'AllowRewind',
  'The rewind key moves the song back, and the notes from there count again. The notes need RS Re-ARMed 1.11.0.',
  None,
  'Toggle Switches'),
 ('Enable Looping',
  'AllowLooping',
  'Set a loop with the loop keys in Learn a Song and Non-Stop Play. Pausing in a loop makes its notes count again '
  '(needs RS Re-ARMed 1.11.0).',
  None,
  'Toggle Switches'),
 ('Linear Riff Repeater',
  'LinearRiffRepeater',
  "The Riff Repeater slider's percent is the song speed (normally 68% plays at about 50%).",
  None,
  'Toggle Switches'),
 ('Bypass 2+ RTC MessageBox',
  'BypassTwoRTCMessageBox',
  'No popup when two Real Tone cables are connected.',
  None,
  'Toggle Switches'),
 ('Audio In Background',
  'AllowAudioInBackground',
  'The song keeps playing, with sound, while another app is active.',
  None,
  'Toggle Switches'),
 ('Override Input Volume',
  'OverrideInputVolumeEnabled',
  'Keeps your input device at a set volume.',
  None,
  'Toggle Switches'),
 ('Remove Previews', 'SongPreviews', 'No song previews while you browse the song lists.', None, 'Toggle Switches'),
 ('Allow RR Speed Above 100',
  'RRSpeedAboveOneHundred',
  'The RR speed key raises Riff Repeater speed past 100%; Control + the key lowers it.',
  None,
  'Toggle Switches'),
 ('Screenshot Scores',
  'ScreenShotScores',
  'Saves each score screen as a picture in Pictures › RS Re-ARMed.',
  None,
  'Toggle Switches'),
 ('Control Game Volume',
  'VolumeControl',
  "The audio keys raise each channel's volume; Control + the key lowers it.",
  None,
  'Toggle Switches'),
 ('Remove Lyrics', 'Lyrics', 'Hides the lyrics.', None, 'Toggle Switches'),
 ('Fretless Mode', 'Fretless', 'Hides the fret wires on the neck.', None, 'Toggle Switches'),
 ('Remove Inlays', 'Inlays', 'Hides the position dots on the neck.', None, 'Toggle Switches'),
 ('Remove Lane Markers', 'LaneMarkers', 'Hides the lane lines on the note highway.', None, 'Toggle Switches'),
 ('Custom String Colors',
  'CustomStringColors',
  'The strings, and the notes unless they have their own colors, in your own colors.',
  None,
  'Toggle Switches'),
 ('Separate Note Colors', 'SeparateNoteColors', 'The notes get their own colors.', None, 'Toggle Switches'),
 ('Custom Highway Colors',
  'CustomHighwayColors',
  'The lanes, gutters and fret numbers in your own colors.',
  None,
  'Highway Colors'),
 ('Rainbow Strings',
  'RainbowStrings',
  'The rainbow strings key cycles the strings through the colors.',
  None,
  'Toggle Switches'),
 ('Rainbow Notes',
  'RainbowNotes',
  'The rainbow notes key cycles the notes through the colors, in a song.',
  None,
  'Toggle Switches'),
 ('Extended Range Support',
  'ExtendedRange',
  'Extended range colors in songs tuned low enough for a 7-string guitar or 5-string bass.',
  None,
  'Toggle Switches'),
 ('Greenscreen Wall',
  'GreenScreenWall',
  'Only the wall behind the stage goes black; the amps stay. Toggle Loft, when off, wins.',
  None,
  'Toggle Switches'),
 ('Remove Fingerprints',
  'RemoveFingerprints',
  'Hides the hand indicators (the fingerprints and their finger numbers) of chords on the neck.',
  None,
  'Toggle Switches'),
 ('Prevent Pause Mid Song',
  'PreventMidSongPause',
  "In a song, another app coming to the front doesn't pause the game.",
  None,
  'Toggle Switches'),
 ('Prevent Buggy Tones',
  'FixBrokenTones',
  "A tone change that never ends doesn't leave the game playing the clean tone. Needs RS Re-ARMed 1.11.0.",
  None,
  'Toggle Switches'),
 ('Custom NSP Timer',
  'UseCustomNSPTimer',
  'Your own time between songs in Non-Stop Play (10.99 seconds in the game).',
  None,
  'Toggle Switches'),
 ('Start On Secondary Monitor',
  'SecondaryMonitor',
  "Moves the game's window to another screen when the game starts.",
  None,
  'Toggle Switches'),
 ('Show Current Note',
  'ShowCurrentNoteOnScreen',
  'The note you play, as the game hears it: in a song left of the middle, elsewhere at the top. Needs RS Re-ARMed '
  '1.11.0.',
  None,
  'Toggle Switches'),
 ('Nashville Numbers',
  'NashvilleNumbers',
  "In a song, its chord as a numeral of the song's key (IV, vi, ♭VII) and the next one, right of the middle. The key "
  "is guessed from the song's notes; the key gives the song another. Needs RS Re-ARMed 1.13.0 (Learn & Play 1.12.0).",
  None,
  'Toggle Switches'),
 ('Guitar Speak',
  'GuitarSpeak',
  "Play notes on your guitar to press keys in the game's menus.",
  None,
  'Toggle Switches'),
 ('Show Current Accuracy',
  'DisplayCurrentAccuracy',
  'In a song, the notes you hit out of the notes played so far, under the song timer. Needs RS Re-ARMed 1.11.0; in '
  "Learn & Play's Score Attack 1.14.0.",
  None,
  'Toggle Switches'),
 ('Custom Song List Titles',
  'CustomSongListTitles',
  'Your own names for the song lists. Needs RS Re-ARMed 1.11.0.',
  None,
  'Toggle Switches'),
 ('More Song Lists',
  'MoreSongLists',
  'Your profiles get up to 20 song lists. When the game starts.',
  None,
  'Toggle Switches'),
 ('Custom Tunings',
  'CustomTunings',
  "The game names your tunings where it showed CUSTOM TUNING. From the game's next start.",
  None,
  'Toggle Switches'),
 ('Change Default Tones',
  'DefaultTones',
  "Tones saved in your profiles become the game's default tones. From the game's next start.",
  None,
  'Toggle Switches'),
 ('Backup Profile',
  'BackupProfile',
  'Backs up your profiles when this app opens, and every 10 minutes while the game runs (when they changed).',
  None,
  'GUI Settings'),
 ('Camera Director',
  'CameraDirector',
  'Your own view of the note highway: zoom, height, side and tilt, with keys in a song.',
  None,
  'Toggle Switches'),
 ('Sunlight',
  'Sunlight',
  'For a screen outdoors: the sunlight key goes through off, bright and daylight.',
  None,
  'Toggle Switches'),
 ('Your Own Plug-in (ToneHost)',
  'ToneHost',
  "rs-tonehost plays the guitar through your Audio Unit and follows the game's tones.",
  None,
  'Toggle Switches'),
 ('Song Stems',
  'SongStems',
  'Takes the guitar or the bass out of the song you play, at a level of your own: a line of the volume mixer, with '
  'its own key. rs-stems separates each song on the Neural Engine. Needs RS Re-ARMed 1.12.0.',
  None,
  'Toggle Switches'),
 ('Pitch Shifter',
  'PitchShifter',
  'The guitar a few semitones lower before the game hears it: a song in E flat on a guitar in E, without retuning, '
  'or one off concert pitch (A428). Notes, tuner and tones follow.',
  'In Learn & Play it needs the RS Re-ARMed after 1.17.1',
  'Toggle Switches'),
 ('Discord Rich Presence',
  'DiscordRichPresence',
  'Discord shows that you play RS Re-ARMed, and the song, its artist and the game mode while you play one. Needs the '
  'Discord app running on this Mac.',
  None,
  'Toggle Switches'),
 ('Seven-String Guitar',
  'SevenString',
  "7- and 8-string guitar and 5- and 6-string bass charts (DotCharter's, RS Extended Range's native packages), after "
  "RS Extended Range (rs7string). From the game's next start.",
  'Needs RS Re-ARMed 1.12.0 in Learn & Play, 1.13.0 on the Mac',
  'Toggle Switches'),
 ('Plain Packages',
  'PlainPackages',
  'Unencrypted song archives, as DotCharter writes its 7-string charts, load as the encrypted ones do. From the '
  "game's next start.",
  'Needs RS Re-ARMed 1.12.0 in Learn & Play, 1.13.0 on the Mac',
  'Toggle Switches')]

# The sidebar's pages: (name, the Mac's symbol for it, its mods' keys in order, a footnote or None)
CATEGORIES = [('Screen',
  'tv',
  ['ToggleLoft',
   'GreenScreenWall',
   'Skyline',
   'Lyrics',
   'ShowSongTimer',
   'DisplayCurrentAccuracy',
   'ShowCurrentNoteOnScreen',
   'NashvilleNumbers',
   'Sunlight',
   'SecondaryMonitor',
   'ScreenShotScores'],
  None),
 ('Highway & Neck',
  'guitars',
  ['CameraDirector', 'Headstock', 'Fretless', 'Inlays', 'LaneMarkers', 'RemoveFingerprints', 'ExtendedRange'],
  None),
 ('Colors',
  'paintpalette',
  ['CustomStringColors', 'SeparateNoteColors', 'CustomHighwayColors', 'RainbowStrings', 'RainbowNotes'],
  'The notes follow the strings unless Separate Note Colors is on. Rainbow Strings and Rainbow Notes turn on with '
  'their keys. These need RS Re-ARMed 1.9.0; the note and highway colors need its Metal renderer too.'),
 ('Practice',
  'repeat',
  ['AllowRewind', 'AllowLooping', 'RRSpeedAboveOneHundred', 'LinearRiffRepeater', 'PreventMidSongPause'],
  None),
 ('Sound & Tones',
  'speaker.wave.2',
  ['VolumeControl',
   'OverrideInputVolumeEnabled',
   'AllowAudioInBackground',
   'BypassTwoRTCMessageBox',
   'FixBrokenTones',
   'DefaultTones',
   'ToneHost',
   'SongStems',
   'PitchShifter'],
  None),
 ('Songs & Lists',
  'music.note.list',
  ['ForceReEnumeration',
   'SongPreviews',
   'UseCustomNSPTimer',
   'MoreSongLists',
   'CustomSongListTitles',
   'CustomTunings'],
  None),
 ('Profiles & Menus',
  'person.crop.circle',
  ['ForceProfileLoad', 'BackupProfile', 'GuitarSpeak', 'DiscordRichPresence'],
  None),
 ('Seven-String', '7.circle', ['SevenString', 'PlainPackages'], None)]

# Mods of the Windows GUI that the library hasn't got
NOT_YET = ['Auto Tune Song', 'Fast Song Scan', 'Fast Profile Load/Save']

# The keys: (label, section, key, the mod it belongs to or None)
MOD_KEYBINDS = [('Toggle Loft', 'Keybinds', 'ToggleLoftKey', 'ToggleLoft'),
 ('Show Song Timer', 'Keybinds', 'ShowSongTimerKey', 'ShowSongTimer'),
 ('Force ReEnumeration', 'Keybinds', 'ForceReEnumerationKey', 'ForceReEnumeration'),
 ('Riff Repeater Speed', 'Keybinds', 'RRSpeedKey', 'RRSpeedAboveOneHundred'),
 ('Loop Start', 'Keybinds', 'LoopStartKey', 'AllowLooping'),
 ('Loop End', 'Keybinds', 'LoopEndKey', 'AllowLooping'),
 ('Rewind', 'Keybinds', 'RewindKey', 'AllowRewind'),
 ('Remove Lyrics', 'Keybinds', 'RemoveLyricsKey', 'Lyrics'),
 ('Camera Zoom', 'Keybinds', 'CameraZoomKey', 'CameraDirector'),
 ('Camera Height', 'Keybinds', 'CameraHeightKey', 'CameraDirector'),
 ('Camera Side', 'Keybinds', 'CameraSideKey', 'CameraDirector'),
 ('Camera Tilt', 'Keybinds', 'CameraTiltKey', 'CameraDirector'),
 ('Camera Reset', 'Keybinds', 'CameraResetKey', 'CameraDirector'),
 ('Sunlight', 'Keybinds', 'SunlightKey', 'Sunlight'),
 ('Pitch Shifter Down', 'Keybinds', 'PitchShifterDownKey', 'PitchShifter'),
 ('Pitch Shifter Up', 'Keybinds', 'PitchShifterUpKey', 'PitchShifter'),
 ('Nashville Numbers Key', 'Keybinds', 'NashvilleKeyKey', 'NashvilleNumbers'),
 ('Rainbow Strings', 'Keybinds', 'RainbowStringsKey', 'RainbowStrings'),
 ('Rainbow Notes', 'Keybinds', 'RainbowNotesKey', 'RainbowNotes'),
 ('Toggle Extended Range', 'Keybinds', 'ToggleExtendedRangeKey', 'ExtendedRange')]
AUDIO_KEYBINDS = [('Master Volume', 'Audio Keybindings', 'MasterVolumeKey', 'VolumeControl'),
 ('Song Volume', 'Audio Keybindings', 'SongVolumeKey', 'VolumeControl'),
 ('Player 1 Volume', 'Audio Keybindings', 'Player1VolumeKey', 'VolumeControl'),
 ('Player 2 Volume', 'Audio Keybindings', 'Player2VolumeKey', 'VolumeControl'),
 ('Microphone Volume', 'Audio Keybindings', 'MicrophoneVolumeKey', 'VolumeControl'),
 ('Voice-Over Volume', 'Audio Keybindings', 'VoiceOverVolumeKey', 'VolumeControl'),
 ('SFX Volume', 'Audio Keybindings', 'SFXVolumeKey', 'VolumeControl'),
 ('Guitar or Bass in Song', 'Audio Keybindings', 'SongStemVolumeKey', 'SongStems'),
 ('Change Selected Volume', 'Audio Keybindings', 'ChangedSelectedVolumeKey', 'VolumeControl'),
 ('Show Volume Mixer', 'Audio Keybindings', 'DisplayMixerKey', 'VolumeControl'),
 ('Mute Player 1', 'Audio Keybindings', 'MutePlayer1Key', None),
 ('Mute Player 2', 'Audio Keybindings', 'MutePlayer2Key', None)]

# Guitar Speak's keys, each pressed by a note ([Guitar Speak], a MIDI note; 0 none): (label, key)
GUITAR_SPEAK_KEYS = [('Delete', 'GuitarSpeakDeleteWhen'),
 ('Space', 'GuitarSpeakSpaceWhen'),
 ('Enter', 'GuitarSpeakEnterWhen'),
 ('Tab', 'GuitarSpeakTabWhen'),
 ('Page Up', 'GuitarSpeakPGUPWhen'),
 ('Page Down', 'GuitarSpeakPGDNWhen'),
 ('Up Arrow', 'GuitarSpeakUPWhen'),
 ('Down Arrow', 'GuitarSpeakDNWhen'),
 ('Escape', 'GuitarSpeakESCWhen'),
 ('Open Bracket', 'GuitarSpeakOBracketWhen'),
 ('Close Bracket', 'GuitarSpeakCBracketWhen'),
 ('Tilde', 'GuitarSpeakTildeaWhen'),
 ('Forward Slash', 'GuitarSpeakForSlashWhen'),
 ('Option', 'GuitarSpeakAltWhen'),
 ('Stop / Start Guitar Speak', 'GuitarSpeakCloseWhen')]

# Extended Range's tunings, semitones from E standard: (value, label)
EXTENDED_RANGE_TUNINGS = [('-1', 'Eb (-1)'),
 ('-2', 'D (-2)'),
 ('-3', 'C# (-3)'),
 ('-4', 'C (-4)'),
 ('-5', 'B (-5)'),
 ('-6', 'Bb (-6)'),
 ('-7', 'A (-7)'),
 ('-8', 'Ab (-8)'),
 ('-9', 'G (-9)'),
 ('-10', 'F# (-10)'),
 ('-11', 'F (-11)'),
 ('-12', 'E (-12)')]

STRING_NAMES = ['Low E', 'A', 'D', 'G', 'B', 'High E']
DEFAULT_COLORS = ['FF4F5A', 'E2C102', '1DACF9', 'FF9216', '3FCC0C', 'C825ED']
DEFAULT_COLORBLIND_COLORS = ['C12A2A', 'A3F400', '1DACF9', 'DB7F41', '00C68E', '7648A8']
LOW_B_COLOR = "C8C8C8"
LOW_F7_COLOR = "FF66CC"

# [Seven String]'s spacing keys: (label, key)
SPACING_KEYS = [('7-string guitar', 'spacing_guitar7'),
 ('8-string guitar', 'spacing_guitar8'),
 ('5-string bass', 'spacing_bass5'),
 ('6-string bass', 'spacing_bass6')]
# [Highway Colors]: (label, key)
HIGHWAY_COLORS = [('Numbered Lanes', 'CustomHighwayNumbered'),
 ('Unnumbered Lanes', 'CustomHighwayUnNumbered'),
 ('Gutters', 'CustomHighwayGutter'),
 ('Fret Numbers', 'CustomFretNubmers')]
# [Custom Tunings]: the tunings Add Common Tunings adds, the strings' semitones from E standard, low E first
COMMON_TUNINGS = [('F Standard', [1, 1, 1, 1, 1, 1]),
 ('C# Drop B', [-5, -3, -3, -3, -3, -3]),
 ('C Drop Bb', [-6, -4, -4, -4, -4, -4]),
 ('B Standard', [-5, -5, -5, -5, -5, -5]),
 ('B Drop A', [-7, -5, -5, -5, -5, -5]),
 ('Bb Standard', [-6, -6, -6, -6, -6, -6]),
 ('A Standard', [-7, -7, -7, -7, -7, -7]),
 ('Double Drop D', [-2, 0, 0, 0, 0, -2]),
 ('Open C', [-4, -2, -2, 0, 1, 0])]
OPEN_STRINGS = [40, 45, 50, 55, 59, 64]  # E standard, MIDI: E2 A2 D3 G3 B3 E4
# [Default Tones]: (label, key, a bass tone suits it)
TONE_SLOTS = [('Rhythm', 'Rhythm', False), ('Lead', 'Lead', False), ('Bass', 'Bass', True)]
# Each Guitarcade game's tone: (label, key)
GUITARCADE_TONES = [('Temple of Bends', 'TempleOfBends'),
 ('Scale Warriors', 'ScaleWarriors'),
 ('String Skip Saloon', 'StringSkipSaloon'),
 ('Scale Racer', 'ScaleRacer'),
 ('Star Chords Laser', 'StarChordsLaser'),
 ('Ninja Slide N', 'NinjaSlideN'),
 ("Hurtlin' Hurdles", 'HurtlinHurdles'),
 ('Harmonic Heist', 'HarmonicHeist'),
 ('Ducks Redux', 'DucksRedux'),
 ('Rainbow Laser', 'RainbowLaser'),
 ("Gone Wailin'", 'GoneWailin')]

# The mods' defaults for keys RSMods.ini lacks (DEFAULTS in src/rsmods_ini.c)
DEFAULTS = {'Toggle Switches': {'RRSpeedAboveOneHundred': 'off',
                     'AllowLooping': 'off',
                     'AllowRewind': 'off',
                     'SongPreviews': 'off',
                     'ShowSongTimer': 'off',
                     'ShowSongTimerWhen': 'manual',
                     'VolumeControl': 'off',
                     'ForceProfileLoad': 'off',
                     'ForceReEnumeration': 'off',
                     'OverrideInputVolumeEnabled': 'off',
                     'OverrideInputVolumeDevice': '',
                     'ScreenShotScores': 'off',
                     'BypassTwoRTCMessageBox': 'off',
                     'AllowAudioInBackground': 'off',
                     'LinearRiffRepeater': 'off',
                     'ToggleLoft': 'off',
                     'ToggleLoftWhen': 'manual',
                     'Headstock': 'off',
                     'RemoveHeadstockWhen': 'song',
                     'Lyrics': 'off',
                     'RemoveLyricsWhen': 'manual',
                     'Skyline': 'off',
                     'ToggleSkylineWhen': 'song',
                     'Fretless': 'off',
                     'Inlays': 'off',
                     'LaneMarkers': 'off',
                     'CameraDirector': 'off',
                     'ToneHost': 'off',
                     'SongStems': 'off',
                     'PitchShifter': 'off',
                     'PitchShifterAuto': 'off',
                     'DiscordRichPresence': 'off',
                     'Sunlight': 'off',
                     'CustomStringColors': '0',
                     'SeparateNoteColors': 'off',
                     'RainbowNotes': 'off',
                     'RainbowStrings': 'off',
                     'ProfileToLoad': '',
                     'RemoveFingerprints': 'off',
                     'GreenScreenWall': 'off',
                     'UseCustomNSPTimer': 'off',
                     'SecondaryMonitor': 'off',
                     'ExtendedRange': 'off',
                     'ExtendedRangeDropTuning': 'off',
                     'ExtendedRangeFixBassTuning': 'off',
                     'ShowCurrentNoteOnScreen': 'off',
                     'NashvilleNumbers': 'off',
                     'GuitarSpeak': 'off',
                     'PreventMidSongPause': 'off',
                     'FixBrokenTones': 'off',
                     'DisplayCurrentAccuracy': 'off',
                     'CustomSongListTitles': 'off',
                     'CustomTunings': 'off',
                     'DefaultTones': 'off',
                     'MoreSongLists': 'off',
                     'SevenString': 'off',
                     'PlainPackages': 'off',
                     'PlainPackagesPC': 'on'},
 'Seven String': {'string6_N': '',
                  'string6_CB': '',
                  'ExtendedRangeColor': 'on',
                  'ChordWideMisses': '2',
                  'TuningNames': 'on',
                  'TuningNamePrefix': '',
                  'TuningNameSuffix': '7Str',
                  'Headstock7': 'on',
                  'Headstock7Wood': '0.6',
                  'string7_N': '',
                  'string7_CB': '',
                  'spacing_guitar7': '',
                  'spacing_guitar8': '',
                  'spacing_bass5': '',
                  'spacing_bass6': '',
                  'string7_line': '1',
                  'diagrams7': '1',
                  'lowrange': '1',
                  'bass_high_c_b': '1'},
 'Default Tones': {'Rhythm': '',
                   'Lead': '',
                   'Bass': '',
                   'TempleOfBends': '',
                   'ScaleWarriors': '',
                   'StringSkipSaloon': '',
                   'ScaleRacer': '',
                   'StarChordsLaser': '',
                   'NinjaSlideN': '',
                   'HurtlinHurdles': '',
                   'HarmonicHeist': '',
                   'DucksRedux': '',
                   'RainbowLaser': '',
                   'GoneWailin': ''},
 'Mod Settings': {'RRSpeedInterval': '2',
                  'LoopingLeadUp': '0',
                  'RewindBy': '5000',
                  'RewindLeadup': '2000',
                  'VolumeControlInterval': '5',
                  'CheckForNewSongsInterval': '5000',
                  'OverrideInputVolume': '17',
                  'CameraZoom': '100',
                  'CameraHeight': '0',
                  'CameraSide': '0',
                  'CameraTilt': '0',
                  'SunlightMode': '1',
                  'SeparateNoteColorsMode': '0',
                  'CustomNSPTimeLimit': '10000',
                  'SecondaryMonitorXPosition': '0',
                  'SecondaryMonitorYPosition': '0',
                  'ExtendedRangeModeAt': '-5',
                  'NumberOfSongLists': '6',
                  'SongStemsGuitarLevel': '0',
                  'SongStemsBassLevel': '0',
                  'SongStemsCacheMB': '500',
                  'PitchShifterSemitones': '-1',
                  'PitchShifterA4': '440',
                  'PitchShifterGuitarTuning': '0',
                  'NashvilleStyle': 'roman',
                  'NashvilleMinor': 'tonic',
                  'NashvilleDetail': 'simple',
                  'NashvilleChords': 'song'},
 'Keybinds': {'RRSpeedKey': 'R',
              'LoopStartKey': 'Y',
              'LoopEndKey': 'U',
              'RewindKey': 'Z',
              'ShowSongTimerKey': 'I',
              'ForceReEnumerationKey': 'F',
              'ToggleLoftKey': 'T',
              'RemoveLyricsKey': 'L',
              'CameraZoomKey': 'K',
              'CameraHeightKey': 'H',
              'CameraSideKey': 'D',
              'CameraTiltKey': 'M',
              'CameraResetKey': 'J',
              'SunlightKey': 'G',
              'PitchShifterDownKey': 'VK_OEM_COMMA',
              'PitchShifterUpKey': 'VK_OEM_PERIOD',
              'RainbowNotesKey': 'N',
              'RainbowStringsKey': 'V',
              'ToggleExtendedRangeKey': 'E',
              'NashvilleKeyKey': 'Q'},
 'Guitar Speak': {'GuitarSpeakDeleteWhen': '0',
                  'GuitarSpeakSpaceWhen': '0',
                  'GuitarSpeakEnterWhen': '0',
                  'GuitarSpeakTabWhen': '0',
                  'GuitarSpeakPGUPWhen': '0',
                  'GuitarSpeakPGDNWhen': '0',
                  'GuitarSpeakUPWhen': '0',
                  'GuitarSpeakDNWhen': '0',
                  'GuitarSpeakESCWhen': '0',
                  'GuitarSpeakCloseWhen': '0',
                  'GuitarSpeakOBracketWhen': '0',
                  'GuitarSpeakCBracketWhen': '0',
                  'GuitarSpeakTildeaWhen': '0',
                  'GuitarSpeakForSlashWhen': '0',
                  'GuitarSpeakAltWhen': '0',
                  'GuitarSpeakWhileTuning': 'off'},
 'GUI Settings': {'BackupProfile': 'on', 'NumberOfBackups': '50'},
 'Audio Keybindings': {'MasterVolumeKey': '5',
                       'SongVolumeKey': '6',
                       'Player1VolumeKey': '7',
                       'Player2VolumeKey': '8',
                       'MicrophoneVolumeKey': '9',
                       'VoiceOverVolumeKey': '0',
                       'SFXVolumeKey': 'S',
                       'DisplayMixerKey': 'P',
                       'MutePlayer1Key': 'X',
                       'MutePlayer2Key': 'C',
                       'ChangedSelectedVolumeKey': 'B',
                       'SongStemVolumeKey': '4'},
 'Highway Colors': {'CustomHighwayColors': 'off',
                    'CustomHighwayNumbered': '',
                    'CustomHighwayUnNumbered': '',
                    'CustomHighwayGutter': '',
                    'CustomFretNubmers': ''}}


def mod(key):
    """(label, key, help, note, section) of a mod."""
    for m in MODS:
        if m[1] == key:
            return m
    return None


def category_mods(name):
    for c in CATEGORIES:
        if c[0] == name:
            return [mod(k) for k in c[2] if mod(k)]
    return []


def keybinds_of(mod_key):
    return [k for k in MOD_KEYBINDS + AUDIO_KEYBINDS if k[3] == mod_key]


def note_name(midi):
    """A MIDI note's name, as the library shows it: E2 (0 is C-1)."""
    names = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
    return "" if midi < 0 else "%s%d" % (names[midi % 12], midi // 12 - 1)


def tuning_strings(value):
    """A [Custom Tunings] value: six whole numbers, spaces or commas between (rsm_tuning_parse); None otherwise."""
    parts = value.replace(",", " ").split()
    try:
        numbers = [int(p) for p in parts]
    except ValueError:
        return None
    if len(numbers) != 6 or any(not -24 <= n <= 24 for n in numbers) or any(not p.lstrip("+-").isdigit() for p in parts):
        return None
    return numbers


def tuning_value(strings):
    return " ".join(str(s) for s in strings)


def tuning_notes(strings):
    """The notes of a tuning, low string first: "B1 E2 A2 D3 F#3 B3"."""
    return " ".join(note_name(o + s) for o, s in zip(OPEN_STRINGS, strings))


def spacing_text(slider):
    """A spacing slider's value as the file has it: empty below 0.5 (the game's own), else 0.5 to 4.0."""
    return "" if slider < 0.5 else "%.1f" % min(slider, 4)


def spacing_slider(text):
    try:
        v = float(text.strip())
    except ValueError:
        return 0.0
    return v if 0.5 <= v <= 4 else 0.0


# --- Linux's own -------------------------------------------------------------------------------------------------
# The mods the Linux library has not got (linux/README.md), each with what its row says under its help. The switch
# stays, so that one left on in a file from a Mac can be turned off; its settings are not shown.
MAC_HELPER = "Not on Linux: its helper is a Mac program."
NOT_ON_LINUX = {
    "ToneHost": MAC_HELPER,
}
# A note of the Mac app's that says which RS Re-ARMed an edition needs: Linux's build has it all
MAC_NOTES = ("Needs RS Re-ARMed 1.12.0 in Learn & Play, 1.13.0 on the Mac", "In Learn & Play it needs the RS Re-ARMed after 1.17.1")
# Words that name a Mac, in Linux's
LINUX_HELP = {
    "SongStems": "Takes the guitar or the bass out of the song you play, at a level of your own: a line of the volume "
                 "mixer, with its own key. rs-stems separates each song on the CPU, or on an NVIDIA GPU once Set Up "
                 "GPU in its settings has set that up (with CUDA and cuDNN from the distribution, or downloaded).",
    "DiscordRichPresence": "Discord shows that you play RS Re-ARMed, and the song, its artist and the game mode while you "
                           "play one. Needs the Discord app running on this computer.",
    "ScreenShotScores": "Saves each score screen as a picture in Pictures/RS Re-ARMed.",
}
LINUX_FOOTNOTES = {
    "Colors": "The notes follow the strings unless Separate Note Colors is on. Rainbow Strings and Rainbow Notes turn on "
              "with their keys.",
}


def linux_help(m):
    return LINUX_HELP.get(m[1], m[2])


def linux_note(m):
    """What a mod's row says in orange under its help on Linux, or None."""
    if m[1] in NOT_ON_LINUX:
        return NOT_ON_LINUX[m[1]]
    return None if m[3] in MAC_NOTES else m[3]


def linux_footnote(category):
    return LINUX_FOOTNOTES.get(category[0], category[3])
