#!/usr/bin/env python3
"""The Linux settings app (linux/gui): its lists held to the Mac app's sources (gui/Sources/RSModsMac), the Mac
app's own tests of the settings file, the store, the library and the backups on the Linux modules, and, where
there is GTK and a display, every page of the window made with every mod on, a switch turned and a key recorded.

    python3 linux/gui/test_gui.py        (test.sh runs it on Linux; the first part runs anywhere)
"""
import datetime
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import unittest.mock
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import backups  # noqa: E402
import captions  # noqa: E402
import catalog  # noqa: E402
import gpu  # noqa: E402
import keys  # noqa: E402
import library  # noqa: E402
from ini import IniDocument  # noqa: E402
from store import Prefs, SettingsStore  # noqa: E402

SWIFT = os.path.join(HERE, "..", "..", "gui", "Sources", "RSModsMac")
STR = r'"((?:[^"\\]|\\.)*)"'


def swift(name):
    with open(os.path.join(SWIFT, name), encoding="utf-8") as f:
        return f.read()


def s(literal):
    """A Swift string literal's value."""
    return re.sub(r"\\u\{([0-9A-Fa-f]+)\}", lambda m: chr(int(m.group(1), 16)), literal).replace('\\"', '"').replace("\\\\", "\\")


class TheMacsLists(unittest.TestCase):
    """catalog.py is Catalog.swift: a mod added to the Mac app and not here fails a test."""

    @classmethod
    def setUpClass(cls):
        cls.src = swift("Catalog.swift")
        cls.sections = dict(re.findall(r'static let (\w+) = "([^"]+)"', cls.src[cls.src.index("enum Section"):cls.src.index("struct ModToggle")]))

    def block(self, start, end="\n    ]"):
        b = self.src[self.src.index(start):]
        return b[:b.index(end)]

    def test_the_sections(self):
        self.assertEqual(catalog.SECTIONS, self.sections)

    def test_the_mods(self):
        mods = [(s(m.group(1)), m.group(2), s(m.group(3)), s(m.group(4)) if m.group(4) else None,
                 self.sections[m.group(5)] if m.group(5) else self.sections["toggles"])
                for m in re.finditer(r'ModToggle\(label: %s, key: %s,\s*help: %s(?:,\s*note: %s)?(?:,\s*section: Section\.(\w+))?\)'
                                     % (STR, STR, STR, STR), self.block("static let mods: [ModToggle]", "// The sidebar's pages"))]
        self.assertGreater(len(mods), 45)
        self.assertEqual(catalog.MODS, mods)

    def test_the_pages_and_every_mod_on_one(self):
        pages = [(s(m.group(1)), m.group(2), re.findall(r'"(\w+)"', m.group(3)), s(m.group(4)) if m.group(4) else None)
                 for m in re.finditer(r'ModCategory\(name: %s, icon: %s, keys: \[(.*?)\](?:,\s*footnote: %s)?\)' % (STR, STR, STR),
                                      self.block("static let categories", "// The keys of a mod, for its row"), re.S)]
        self.assertEqual([tuple(c) for c in catalog.CATEGORIES], [tuple(p) for p in pages])
        placed = [k for c in catalog.CATEGORIES for k in c[2]]
        self.assertEqual(sorted(placed), sorted(m[1] for m in catalog.MODS))

    def test_the_keys(self):
        for mine, name in ((catalog.MOD_KEYBINDS, "modKeybinds"), (catalog.AUDIO_KEYBINDS, "audioKeybinds")):
            theirs = [(s(m.group(1)), self.sections[m.group(2)], m.group(3), m.group(4))
                      for m in re.finditer(r'Keybind\(label: %s, section: Section\.(\w+), key: "(\w+)",\s*mod: (?:"(\w+)"|nil)\)' % STR,
                                           self.block("static let %s: [Keybind]" % name))]
            self.assertEqual(mine, theirs, name)
        for b in catalog.MOD_KEYBINDS + catalog.AUDIO_KEYBINDS:
            self.assertIn(b[2], catalog.DEFAULTS[b[1]], b[2])
            self.assertTrue(b[3] is None or catalog.mod(b[3]), b)

    def test_the_defaults(self):
        theirs = {}
        for m in re.finditer(r"Section\.(\w+): \[(.*?)\],\n", self.src[self.src.index("static let defaults"):], re.S):
            theirs[self.sections[m.group(1)]] = dict((k, s(v)) for k, v in re.findall(r'"(\w+)": %s' % STR, m.group(2)))
        self.assertEqual(catalog.DEFAULTS, theirs)

    def test_the_other_lists(self):
        def pairs(name):
            return [(s(a), s(b)) for a, b in re.findall(r"\(%s, %s\)" % (STR, STR), self.block("static let %s" % name))]
        self.assertEqual(catalog.GUITAR_SPEAK_KEYS, pairs("guitarSpeakKeys"))
        self.assertEqual(catalog.EXTENDED_RANGE_TUNINGS, pairs("extendedRangeTunings"))
        self.assertEqual(catalog.SPACING_KEYS, pairs("spacingKeys"))
        self.assertEqual(catalog.HIGHWAY_COLORS, pairs("highwayColors: ["))  # (not the section's name, before it)
        self.assertEqual(catalog.GUITARCADE_TONES, pairs("guitarcadeTones"))
        self.assertEqual(catalog.COMMON_TUNINGS, [(s(n), [int(x) for x in v.split(",")]) for n, v in re.findall(
            r"\(%s, \[([-\d, ]+)\]\)" % STR, self.block("static let commonTunings", "static let openStrings"))])
        self.assertEqual(catalog.TONE_SLOTS, [(s(a), s(b), c == "true") for a, b, c in re.findall(
            r"\(%s, %s, (true|false)\)" % (STR, STR), self.block("static let toneSlots", "// Each Guitarcade"))])
        for mine, name in ((catalog.STRING_NAMES, "stringNames"), (catalog.DEFAULT_COLORS, "defaultColors"),
                           (catalog.DEFAULT_COLORBLIND_COLORS, "defaultColorblindColors")):
            self.assertEqual(mine, re.findall(STR, re.search(r"static let %s = \[(.*?)\]" % name, self.src).group(1)))
        self.assertEqual(catalog.NOT_YET, re.findall(STR, self.block("static let notYetOnMac", "static let modKeybinds")))
        self.assertIn('static let lowBColor = "%s"' % catalog.LOW_B_COLOR, self.src)
        self.assertIn('static let lowF7Color = "%s"' % catalog.LOW_F7_COLOR, self.src)

    def test_the_small_print(self):
        settings = re.sub(r"\\u\{([0-9A-Fa-f]+)\}", lambda m: chr(int(m.group(1), 16)), swift("ModSettings.swift"))
        for text in captions.MACS:
            self.assertIn(text, settings, text[:40])
        self.assertIn(captions.KEYBINDINGS_AUDIO, swift("Views.swift"))

    def test_every_mod_with_settings_on_the_mac_has_them_here(self):
        """The Mac app's settings, mod by mod (ModSettings.mods), are in app.py but for the mods Linux has not got."""
        theirs = set(re.findall(r'"(\w+)"', re.search(r"static let mods: Set<String> = \[(.*?)\]", swift("ModSettings.swift"), re.S).group(1)))
        with open(os.path.join(HERE, "app.py"), encoding="utf-8") as f:
            mine = set(re.findall(r"def settings_(\w+)\(self\)", f.read()))
        self.assertEqual(mine, theirs - set(catalog.NOT_ON_LINUX))
        for key in catalog.NOT_ON_LINUX:
            self.assertTrue(catalog.mod(key), key)
            self.assertTrue(catalog.linux_note(catalog.mod(key)).startswith("Not on Linux"), key)

    def test_the_key_names(self):
        theirs = [(n, int(c, 16)) for n, c in re.findall(r'\("(\w+)", (0x[0-9a-f]+)\)', swift("KeyNames.swift"))]
        self.assertEqual(list(keys.TABLE), theirs)
        for code, name in keys.EVDEV.items():
            self.assertIn(name, keys.CODE, code)
        places = [n for n in keys.EVDEV.values()]
        self.assertEqual(len(places), len(set(places)))  # a key's name is one place on the keyboard
        # every key the mods' defaults use can be pressed here
        for section in (catalog.KEYBINDS, catalog.AUDIO_KEYBINDS_SECTION):
            for value in catalog.DEFAULTS[section].values():
                self.assertIn(value[3:] if value.startswith("VK_") else value, places, value)
        self.assertEqual((keys.ini_value_for_evdev(19), keys.ini_value_for_evdev(51), keys.ini_value_for_evdev(125)), ("R", "VK_OEM_COMMA", None))
        self.assertEqual((keys.display("VK_OEM_COMMA"), keys.display("r"), keys.display("VK_NUMPAD3"), keys.display("VK_PRIOR"), keys.display("")),
                         (",", "R", "Keypad 3", "Page Up", ""))
        self.assertTrue(keys.is_known("") and keys.is_known("VK_F5") and not keys.is_known("VK_NOPE"))

    def test_tunings_notes_and_spacings(self):
        self.assertEqual(catalog.tuning_strings("-5 -5,-5\t-5 -5 -5"), [-5] * 6)
        self.assertIsNone(catalog.tuning_strings("0 0 0 0 0"))
        self.assertIsNone(catalog.tuning_strings("0 0 0 0 0 25"))
        self.assertIsNone(catalog.tuning_strings("0 0 0 0 0 x"))
        self.assertEqual(catalog.tuning_notes([-5] * 6), "B1 E2 A2 D3 F#3 B3")
        self.assertEqual((catalog.note_name(52), catalog.note_name(0), catalog.note_name(-1)), ("E3", "C-1", ""))
        self.assertEqual([catalog.spacing_text(v) for v in (0, 0.4, 0.5, 1.25, 9)], ["", "", "0.5", "1.2", "4.0"])
        self.assertEqual([catalog.spacing_slider(t) for t in ("", "2.5", "0.2", "x")], [0, 2.5, 0, 0])


class TheSettingsFile(unittest.TestCase):
    """The Mac app's IniDocumentTests."""
    text = "; a comment\n[Toggle Switches]\nToggleLoft = on\n\n[Keybinds]\nRewindKey = Z\n"

    def test_a_round_trip_changes_nothing(self):
        self.assertEqual(IniDocument(self.text).text, self.text)

    def test_reads_ignore_case_and_the_last_wins(self):
        d = IniDocument("[A]\nkey = 1\nKEY = 2\n")
        self.assertEqual(d.value("a", "Key"), "2")
        self.assertIsNone(d.value("a", "other"))

    def test_set_changes_the_line_in_place(self):
        d = IniDocument(self.text)
        d.set("Toggle Switches", "ToggleLoft", "off")
        self.assertEqual(d.text, self.text.replace("ToggleLoft = on", "ToggleLoft = off"))

    def test_set_changes_every_occurrence(self):
        d = IniDocument("[A]\nk = 1\nk = 2\n")
        d.set("A", "k", "3")
        self.assertEqual(d.value("A", "k"), "3")
        self.assertNotIn("= 1", d.text)

    def test_a_new_key_goes_in_its_section(self):
        d = IniDocument(self.text)
        d.set("Toggle Switches", "Sunlight", "on")
        self.assertLess(d.lines.index("Sunlight = on"), d.lines.index("[Keybinds]"))

    def test_a_new_section_goes_at_the_end(self):
        d = IniDocument(self.text)
        d.set("Highway Colors", "CustomHighwayColors", "on")
        self.assertTrue(d.text.endswith("[Highway Colors]\nCustomHighwayColors = on\n"))
        self.assertIn("; a comment", d.text)

    def test_an_empty_file(self):
        d = IniDocument("")
        d.set("A", "k", "1")
        self.assertEqual(d.text, "[A]\nk = 1\n")

    def test_a_value_is_one_line(self):
        d = IniDocument("[SongListTitles]\nSongListTitle_1 = \n\n[Keybinds]\nRewindKey = Z\n")
        d.set("SongListTitles", "SongListTitle_1", "Mine\n[Keybinds]\r\nRewindKey = Q")
        self.assertEqual(d.value("SongListTitles", "SongListTitle_1"), "Mine [Keybinds] RewindKey = Q")
        self.assertEqual(d.value("Keybinds", "RewindKey"), "Z")
        d.set_entries("Custom Tunings", [("Low\nB", "-5 -5 -5 -5 -5 -5\nX = 1")])
        self.assertEqual([k for k, _ in d.entries("Custom Tunings")], ["Low B"])

    def test_a_list_section(self):
        d = IniDocument("[A]\nk = 1\n\n[Custom Tunings]\n; how to write one\nB Standard = -5 -5 -5 -5 -5 -5\n"
                        "C# Drop B = -5 -3 -3 -3 -3 -3\n\n[Z]\nz = 2\n")
        e = d.entries("custom tunings")
        self.assertEqual([k for k, _ in e], ["B Standard", "C# Drop B"])
        self.assertEqual(e[0][1], "-5 -5 -5 -5 -5 -5")
        d.set_entries("Custom Tunings", [("Open C", "-4 -2 -2 0 1 0"), ("B Standard", "-5 -5 -5 -5 -5 -5")])
        self.assertEqual(d.text, "[A]\nk = 1\n\n[Custom Tunings]\n; how to write one\nOpen C = -4 -2 -2 0 1 0\n"
                                 "B Standard = -5 -5 -5 -5 -5 -5\n\n[Z]\nz = 2\n")
        d.set_entries("Custom Tunings", [])
        self.assertEqual(d.text, "[A]\nk = 1\n\n[Custom Tunings]\n; how to write one\n\n[Z]\nz = 2\n")
        d.set_entries("Custom Tunings", [("F Standard", "1 1 1 1 1 1")])  # after the section's comment
        self.assertEqual([k for k, _ in d.entries("Custom Tunings")], ["F Standard"])
        self.assertLess(d.lines.index("; how to write one"), d.lines.index("F Standard = 1 1 1 1 1 1"))
        n = IniDocument("[A]\nk = 1\n")
        n.set_entries("Custom Tunings", [("X", "0 0 0 0 0 0")])
        self.assertEqual(n.text, "[A]\nk = 1\n\n[Custom Tunings]\nX = 0 0 0 0 0 0\n")


class Folders(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix="rsm-gui-")
        self.home = os.path.join(self.tmp, "home")
        self.game = os.path.join(self.home, "game")
        os.makedirs(self.game)
        self.prefs = Prefs(os.path.join(self.tmp, "config", "app.ini"))

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def store(self, text=None):
        if text is not None:
            with open(os.path.join(self.game, "RSMods.ini"), "w", encoding="utf-8") as f:
                f.write(text)
        return SettingsStore(self.game, self.prefs)


class TheStore(Folders):
    """The Mac app's SettingsStoreTests, and what the app remembers."""

    def test_custom_string_colors_is_two_or_zero(self):
        st = self.store("")
        self.assertFalse(st.is_on("CustomStringColors"))  # the default, 0, is off
        st.toggle("CustomStringColors", True)
        self.assertEqual(st.value(catalog.TOGGLES, "CustomStringColors"), "2")
        self.assertTrue(st.is_on("CustomStringColors"))
        st.toggle("CustomStringColors", False)
        self.assertEqual(st.value(catalog.TOGGLES, "CustomStringColors"), "0")

    def test_separate_note_colors_sets_both_keys_and_needs_its_mode(self):
        st = self.store("")
        st.toggle("SeparateNoteColors", True)
        self.assertEqual((st.value(catalog.TOGGLES, "SeparateNoteColors"), st.value(catalog.SETTINGS, "SeparateNoteColorsMode")), ("on", "2"))
        self.assertTrue(st.is_on("SeparateNoteColors"))
        st.toggle("SeparateNoteColors", False)
        self.assertEqual(st.value(catalog.SETTINGS, "SeparateNoteColorsMode"), "0")
        self.assertFalse(self.store("[Toggle Switches]\nSeparateNoteColors = on\n").is_on("SeparateNoteColors"))

    def test_highway_colors_live_in_their_own_section(self):
        st = self.store("")
        st.toggle("CustomHighwayColors", True)
        self.assertEqual(st.ini.value(catalog.HIGHWAY_COLORS_SECTION, "CustomHighwayColors"), "on")
        self.assertIsNone(st.ini.value(catalog.TOGGLES, "CustomHighwayColors"))

    def test_a_color_is_cleared_to_empty(self):
        st = self.store("")
        self.assertIsNone(st.color_value(catalog.STRING_COLORS, "string0_N"))
        st.set(catalog.STRING_COLORS, "string0_N", "112233")
        self.assertEqual(st.color_value(catalog.STRING_COLORS, "string0_N"), "112233")
        st.set(catalog.STRING_COLORS, "string0_N", "")
        self.assertIsNone(st.color_value(catalog.STRING_COLORS, "string0_N"))

    def test_a_key_the_game_just_wrote_is_not_lost(self):
        st = self.store("[Mod Settings]\nSunlightMode = 1\n")
        path = os.path.join(self.game, "RSMods.ini")
        with open(path + ".new", "w") as f:   # what rsm_set does: a new file over the old one
            f.write("[Mod Settings]\nSunlightMode = 2\n")
        os.utime(path + ".new", (time.time() + 5, time.time() + 5))
        os.replace(path + ".new", path)
        st.set(catalog.TOGGLES, "ToggleLoft", "on")
        with open(path) as f:
            saved = f.read()
        self.assertIn("SunlightMode = 2", saved)
        self.assertIn("ToggleLoft = on", saved)

    def test_a_key_of_a_mod_that_is_off_is_no_conflict(self):
        both = "[Toggle Switches]\nCameraDirector = on\nRainbowNotes = on\n[Keybinds]\nCameraSideKey = N\nRainbowNotesKey = N\n"
        self.assertIn("Keybinds/CameraSideKey", self.store(both).duplicate_keys())
        self.assertNotIn("Keybinds/CameraSideKey", self.store(both.replace("RainbowNotes = on", "RainbowNotes = off")).duplicate_keys())

    def test_new_keys_round_trip_through_the_file(self):
        st = self.store("")
        self.assertIsNone(st.ini.value(catalog.SEVEN_STRING, "lowrange"))  # absent: the library's default, on
        self.assertEqual(catalog.DEFAULTS[catalog.SEVEN_STRING]["lowrange"], "1")
        st.set(catalog.SEVEN_STRING, "spacing_bass5", "1.5")
        st.set(catalog.SEVEN_STRING, "diagrams7", "0")
        again = self.store()
        self.assertEqual((again.value(catalog.SEVEN_STRING, "spacing_bass5"), again.value(catalog.SEVEN_STRING, "diagrams7")), ("1.5", "0"))

    def test_the_enumeration_mode_is_kept_while_the_mod_is_off(self):
        st = self.store("")
        self.assertEqual(st.enumeration_mode, "manual")
        st.enumeration_mode = "automatic"
        self.assertEqual(st.value(catalog.TOGGLES, "ForceReEnumeration"), "off")  # the mod is off: the file is as it was
        st.toggle("ForceReEnumeration", True)
        self.assertEqual(st.value(catalog.TOGGLES, "ForceReEnumeration"), "automatic")
        st.toggle("ForceReEnumeration", False)
        self.assertEqual(SettingsStore(self.game, Prefs(self.prefs.path)).enumeration_mode, "automatic")

    def test_numbers_in_the_files_units(self):
        st = self.store("[Mod Settings]\nRewindBy = 5000\n")
        self.assertEqual(st.number("RewindBy", 1000), 5.0)
        st.set_number("RewindBy", 7.5, 1000)
        self.assertEqual(st.value(catalog.SETTINGS, "RewindBy"), "7500")

    def test_the_file_is_kept_but_for_the_line_changed(self):
        text = "; mine\n[Toggle Switches]\n; about the loft\nToggleLoft = off\nSomethingElse = 7\n"
        st = self.store(text)
        st.toggle("ToggleLoft", True)
        with open(st.ini_path) as f:
            self.assertEqual(f.read(), text.replace("ToggleLoft = off", "ToggleLoft = on"))
        self.assertEqual(st.status, "Saved. The game picks up changes while it runs.")

    def test_a_folder_that_is_not_there_and_one_chosen(self):
        st = SettingsStore(os.path.join(self.tmp, "nowhere", "game"), self.prefs)
        self.assertFalse(st.folder_exists)
        self.assertIn("wasn't found", st.problem)
        st.set(catalog.TOGGLES, "ToggleLoft", "on")
        self.assertEqual(st.problem, "Not saved: the game folder wasn't found.")
        st.use(self.game)
        self.assertIsNone(st.problem)
        self.assertEqual(SettingsStore(None, Prefs(self.prefs.path)).game_folder, self.game)  # remembered
        self.assertEqual(st.home, self.home)

    def test_the_tones_the_library_listed(self):
        st = self.store("")
        self.assertEqual(st.profile_tones(), [])
        os.makedirs(os.path.join(self.game, "rearmed-mods"))
        with open(os.path.join(self.game, "rearmed-mods", "tones.txt"), "w") as f:
            f.write("guitar\tMy Lead\nbass\tLow One\nnonsense\n")
        self.assertEqual(st.profile_tones(), [("My Lead", False), ("Low One", True)])


class TheLibrary(Folders):
    """The Mac app's ModsLibraryTests, for the one edition Linux has."""

    def tagged(self, version, name):
        path = os.path.join(self.tmp, name)
        with open(path, "wb") as f:
            f.write(b"\x7fELF...rearmed-mods-version:" + version.encode() + b"\0rest " + name.encode())
        return path

    def library(self, version="0.7.0", running=lambda: False):
        return library.ModsLibrary(self.tagged(version, "carried.so"), running)

    def installed(self):
        return os.path.join(self.home, "mods", library.FILE_NAME)

    def test_no_rearmed(self):
        lib = self.library()
        lib.refresh(os.path.join(self.tmp, "elsewhere", "game"))
        self.assertEqual(lib.state, (library.NO_REARMED, None))

    def test_an_app_without_the_library(self):
        lib = library.ModsLibrary("", lambda: False)
        lib.refresh(self.game)
        self.assertEqual(lib.state, (library.NO_BUNDLED, None))

    def test_install_and_remove(self):
        lib = self.library()
        lib.refresh(self.game)
        self.assertEqual(lib.state, (library.NOT_INSTALLED, None))
        lib.install(self.game)
        self.assertEqual(lib.state, (library.INSTALLED, "0.7.0"))
        self.assertEqual(lib.message, "Installed. Start RS Re-ARMed to use the mods.")
        self.assertTrue(os.access(self.installed(), os.X_OK))
        self.assertEqual((lib.title(), lib.kind()), ("Mods 0.7.0 installed", "good"))
        lib.uninstall(self.game)
        self.assertEqual(lib.state, (library.NOT_INSTALLED, None))
        self.assertFalse(os.path.exists(self.installed()))

    def test_an_older_library_is_an_update_and_a_newer_one_never(self):
        lib = self.library()
        os.makedirs(os.path.dirname(self.installed()))
        shutil.copy(self.tagged("0.6.0", "old.so"), self.installed())
        lib.refresh(self.game)
        self.assertEqual(lib.state, (library.UPDATE_AVAILABLE, "0.6.0"))
        self.assertEqual(lib.detail(), "Installed: 0.6.0. Update to this app's version.")
        shutil.copy(self.tagged("0.10.0", "new.so"), self.installed())
        lib.refresh(self.game)
        self.assertEqual(lib.state, (library.NEWER_INSTALLED, "0.10.0"))
        shutil.copy(self.tagged("0.7.0", "other-build.so"), self.installed())  # the same version, another file
        lib.refresh(self.game)
        self.assertEqual(lib.state, (library.UPDATE_AVAILABLE, "0.7.0"))

    def test_nothing_changes_while_the_game_runs(self):
        lib = self.library(running=lambda: True)
        lib.install(self.game)
        self.assertFalse(os.path.exists(self.installed()))
        self.assertEqual(lib.message, "Quit RS Re-ARMed first.")
        lib.refresh(self.game)
        self.assertIsNone(lib.message)  # gone once the app looks again

    # With Song Stems' helper in the app: rs-stems, ONNX Runtime, the model and the licence
    def with_stems(self, helper=b"helper 1"):
        stems = os.path.join(self.tmp, "carried-stems")
        shutil.rmtree(stems, ignore_errors=True)
        os.makedirs(stems)
        for name, data in (("rs-stems", helper), ("libonnxruntime.so.1", b"ort"), ("htdemucs_6s.onnx", b"weights"),
                           ("LICENSE-demucs", b"MIT")):
            with open(os.path.join(stems, name), "wb") as f:
                f.write(data)
        os.chmod(os.path.join(stems, "rs-stems"), 0o755)
        return library.ModsLibrary(self.tagged("0.7.0", "carried.so"), lambda: False, stems)

    def installed_stems(self, name=""):
        return os.path.join(self.home, "stems", name)

    def test_the_stems_helper_goes_with_the_library(self):
        lib = self.with_stems()
        lib.install(self.game)
        self.assertEqual(lib.state, (library.INSTALLED, "0.7.0"))
        with open(self.installed_stems("rs-stems"), "rb") as f:
            self.assertEqual(f.read(), b"helper 1")
        self.assertTrue(os.access(self.installed_stems("rs-stems"), os.X_OK))
        for name in ("libonnxruntime.so.1", "htdemucs_6s.onnx", "LICENSE-demucs"):
            self.assertTrue(os.path.isfile(self.installed_stems(name)), name)
        self.assertEqual(sorted(os.listdir(self.home)), ["game", "mods", "stems"])  # nothing left beside it

    def test_another_helper_is_an_update(self):
        self.with_stems(b"helper 1").install(self.game)
        lib = self.with_stems(b"helper 2")
        lib.refresh(self.game)
        self.assertEqual(lib.state, (library.UPDATE_AVAILABLE, "0.7.0"))
        lib.install(self.game)
        self.assertEqual(lib.state, (library.INSTALLED, "0.7.0"))
        with open(self.installed_stems("rs-stems"), "rb") as f:
            self.assertEqual(f.read(), b"helper 2")

    def test_an_update_keeps_the_helpers_gpu_package(self):
        self.with_stems(b"helper 1").install(self.game)
        os.makedirs(self.installed_stems("gpu/nvidia"))
        with open(self.installed_stems("gpu/nvidia/libcudnn.so.9"), "wb") as f:
            f.write(b"cudnn")
        lib = self.with_stems(b"helper 2")
        lib.install(self.game)
        self.assertEqual(lib.state, (library.INSTALLED, "0.7.0"))
        with open(self.installed_stems("rs-stems"), "rb") as f:
            self.assertEqual(f.read(), b"helper 2")
        with open(self.installed_stems("gpu/nvidia/libcudnn.so.9"), "rb") as f:
            self.assertEqual(f.read(), b"cudnn")
        self.assertEqual(sorted(os.listdir(self.home)), ["game", "mods", "stems"])

    def test_removing_the_mods_removes_the_helper(self):
        lib = self.with_stems()
        lib.install(self.game)
        lib.uninstall(self.game)
        self.assertFalse(os.path.exists(self.installed_stems()))
        self.assertFalse(os.path.exists(self.installed()))

    def test_versions(self):
        self.assertTrue(library.is_newer("0.10.0", "0.9.9"))
        self.assertFalse(library.is_newer("0.7.0", "0.7.0"))
        self.assertFalse(library.is_newer("unknown", "0.1.0"))
        self.assertIsNone(library.version_of(os.path.join(self.tmp, "absent")))


class TheBackups(unittest.TestCase):
    """The Mac app's ProfileBackupsTests."""

    def setUp(self):
        self.home = tempfile.mkdtemp(prefix="rsm-backups-")
        self.game = os.path.join(self.home, "game")
        self.save = os.path.join(self.home, "steam", "123", "221680", "remote")
        self.tier = os.path.join(self.game, "Profile_AutoBackups", "123", "Before GUI")
        os.makedirs(self.save), os.makedirs(self.game)
        self.write("LocalProfiles.json", "list"), self.write("ABCD_PRFLDB", "profile")

    def tearDown(self):
        shutil.rmtree(self.home, ignore_errors=True)

    def write(self, name, text):
        with open(os.path.join(self.save, name), "w") as f:
            f.write(text)

    @staticmethod
    def at(seconds):
        return datetime.datetime.fromtimestamp(1_800_000_000 + seconds, datetime.timezone.utc)

    def test_copies_changed_folders_and_keeps_the_newest(self):
        first = backups.back_up(self.game, 2, self.at(0))
        self.assertEqual([os.path.basename(p) for p in first], ["2027-01-15_08-00-00"])
        with open(os.path.join(first[0], "ABCD_PRFLDB")) as f:
            self.assertEqual(f.read(), "profile")
        self.assertEqual(backups.state(first[0]), backups.state(self.save))  # the files' times are kept
        self.assertEqual(backups.back_up(self.game, 2, self.at(60)), [])     # nothing changed
        for i, text in enumerate(["two", "three!"]):
            self.write("ABCD_PRFLDB", text)
            self.assertEqual(len(backups.back_up(self.game, 2, self.at(120 * (i + 1)))), 1)
        kept = backups.backups(self.tier)
        self.assertEqual([os.path.basename(p) for p in kept], ["2027-01-15_08-02-00", "2027-01-15_08-04-00"])
        with open(os.path.join(kept[1], "ABCD_PRFLDB")) as f:
            self.assertEqual(f.read(), "three!")

    def test_only_account_folders_with_a_profile_list(self):
        os.makedirs(os.path.join(self.home, "steam", "notanaccount", "221680", "remote"))
        os.makedirs(os.path.join(self.home, "steam", "456", "221680", "remote"))
        self.assertEqual([a for a, _ in backups.save_folders(os.path.join(self.home, "steam"))], ["123"])

    def test_other_folders_in_the_tier_are_left_alone(self):
        os.makedirs(os.path.join(self.tier, "my notes"))
        backups.back_up(self.game, 1, self.at(0))
        self.write("ABCD_PRFLDB", "changed")
        backups.back_up(self.game, 1, self.at(600))
        self.assertTrue(os.path.isdir(os.path.join(self.tier, "my notes")))
        self.assertEqual(len(backups.backups(self.tier)), 1)


# The helper's gpu.sh as the app sees it: what it says and leaves, and how it ends (stems/gpu.sh)
FAKE_GPU_SH = r"""case "${1:-}" in
--download)
  printf 'Downloading:\n  nvidia.whl\n#####      10.0%%\r##########  100.0%%\n'
  mkdir -p gpu/nvidia && echo "CUDA 13: ONNX Runtime 1.32.0, with NVIDIA's copies in gpu/nvidia" > gpu/README.txt
  echo Done; exit 0 ;;
--vulkan) printf 'Downloading:\n  webgpu.whl\n' && mkdir -p gpu
  echo "Vulkan: ONNX Runtime's WebGPU plugin 0.6.0, with the system's Vulkan" > gpu/README.txt; echo Done; exit 0 ;;
--remove) rm -rf gpu; echo Removed; exit 0 ;;
--wait) mkdir gpu.new gpu.old; echo ready; sleep 30; exit 0 ;;
*) echo "Song Stems on the GPU needs CUDA 13 and cuDNN 9."; echo "  sudo pacman -S cuda cudnn"
   echo "with the app's words: ${RS_STEMS_APP:-no}, in ${COLUMNS:-80} columns"; exit 3 ;;
esac
"""


class TheGpu(unittest.TestCase):
    """Song Stems on a GPU (gpu.py): what the settings show of it, and the helper's gpu.sh run from them."""

    def setUp(self):
        self.stems = tempfile.mkdtemp(prefix="rsm-gpu-")
        with open(os.path.join(self.stems, gpu.SCRIPT), "w") as f:
            f.write(FAKE_GPU_SH)

    def tearDown(self):
        shutil.rmtree(self.stems, ignore_errors=True)

    def run_it(self, args, stop_at=None):
        ended = threading.Event()
        run = gpu.Run(self.stems, args, lambda: None, lambda status: ended.set())
        if stop_at:
            until = time.monotonic() + 5
            while stop_at not in run.output.text() and time.monotonic() < until:
                time.sleep(0.02)
            run.stop()
        self.assertTrue(ended.wait(10))
        return run

    def test_what_a_terminal_would_show(self):
        out = gpu.Output()
        for chunk in (b"Downloading:\n  #   10.0%", b"\r  ##  20.0%\r", b"  ### 100.0%\r", b"\nDone \xe2\x80", b"\xa6\r\n"):
            out.feed(chunk)
        self.assertEqual(out.text(), "Downloading:\n  ### 100.0%\nDone …")

    def test_the_nvidia_gpu(self):
        class Done:
            def __init__(self, returncode, stdout):
                self.returncode, self.stdout = returncode, stdout

        def missing(*args, **kwargs):
            raise FileNotFoundError("nvidia-smi")
        self.assertEqual(gpu.nvidia_gpu(lambda *a, **k: Done(0, b"NVIDIA GeForce RTX 2080 Ti\n")), "NVIDIA GeForce RTX 2080 Ti")
        self.assertIsNone(gpu.nvidia_gpu(lambda *a, **k: Done(9, b"NVIDIA-SMI has failed\n")))
        self.assertIsNone(gpu.nvidia_gpu(lambda *a, **k: Done(0, b"")))
        self.assertIsNone(gpu.nvidia_gpu(missing))

    def test_what_it_was_set_up_with(self):
        folder = os.path.join(self.stems, gpu.GPU)
        self.assertTrue(gpu.can_set_up(self.stems))
        self.assertIsNone(gpu.set_up(self.stems))
        os.makedirs(folder)
        with open(os.path.join(folder, "README.txt"), "w") as f:
            f.write("CUDA 13: ONNX Runtime 1.32.0, with the system's CUDA and cuDNN\n")
        self.assertEqual(gpu.set_up(self.stems), "CUDA 13, with the system's CUDA and cuDNN")
        os.makedirs(os.path.join(folder, "nvidia"))
        self.assertEqual(gpu.set_up(self.stems), "CUDA 13, with NVIDIA's copies of CUDA and cuDNN")
        os.remove(os.path.join(folder, "README.txt"))
        self.assertEqual(gpu.set_up(self.stems), "With NVIDIA's copies of CUDA and cuDNN")
        with open(os.path.join(folder, "README.txt"), "w") as f:
            f.write("Vulkan: ONNX Runtime's WebGPU plugin 0.6.0, with the system's Vulkan\n")
        shutil.rmtree(os.path.join(folder, "nvidia"))
        self.assertEqual(gpu.set_up(self.stems), gpu.VULKAN)
        os.remove(os.path.join(self.stems, gpu.SCRIPT))
        self.assertFalse(gpu.can_set_up(self.stems))

    def drm(self, *cards):
        """A stand-in for /sys/class/drm: each card (name, its PCI device, its vendor or None), as the kernel has them."""
        drm = os.path.join(self.stems, "drm")
        for name, device, vendor in cards:
            folder = os.path.join(self.stems, "pci", device)
            os.makedirs(os.path.join(drm, name), exist_ok=True)
            os.makedirs(folder, exist_ok=True)
            if vendor:
                with open(os.path.join(folder, "vendor"), "w") as f:
                    f.write(vendor + "\n")
            os.symlink(folder, os.path.join(drm, name, "device"))
        return drm

    def test_the_gpus(self):
        drm = self.drm(("card0", "0000:03:00.0", "0x1002"), ("card0-DP-1", "0000:03:00.0", "0x1002"),
                       ("renderD128", "0000:03:00.0", "0x1002"), ("card1", "simple-framebuffer.0", None),
                       ("card2", "0000:00:02.0", "0x8086"), ("card3", "0000:01:00.0", "0x1af4"))
        self.assertEqual(gpu.gpus(drm), ["AMD", "Intel", "GPU"])
        self.assertEqual(gpu.gpus(os.path.join(self.stems, "none")), [])

    def test_the_helpers_gpu_sh_on_a_system_without_vulkan(self):
        """stems/gpu.sh itself, for two AMD GPUs and no NVIDIA one, where the loader has no Vulkan: it says what to
        install, and downloads nothing."""
        bin_ = os.path.join(self.stems, "bin")
        os.makedirs(bin_)
        for name, text in (("nvidia-smi", "exit 9"), ("ldconfig", "exit 0"), ("curl", "exit 1"), ("rs-stems", "exit 1")):
            where = self.stems if name == "rs-stems" else bin_
            with open(os.path.join(where, name), "w") as f:
                f.write("#!/bin/sh\n" + text + "\n")
            os.chmod(os.path.join(where, name), 0o755)
        shutil.copy(os.path.join(HERE, "..", "..", "stems", gpu.SCRIPT), self.stems)
        drm = self.drm(("card0", "0000:03:00.0", "0x1002"), ("card1", "0000:0a:00.0", "0x1002"))
        env = {"PATH": bin_ + os.pathsep + os.environ.get("PATH", ""), "RS_STEMS_DRM": drm}
        with unittest.mock.patch.dict(os.environ, env):
            run = self.run_it([])
            wrong = self.run_it(["--vulkan", "--download"])
            os.environ["RS_STEMS_DRM"] = os.path.join(self.stems, "none")
            none = self.run_it(["--vulkan"])
        said = run.output.text()
        self.assertEqual(run.status, 1, said)
        self.assertIn("GPUs: AMD (0000:03:00.0), AMD (0000:0a:00.0)", said)
        self.assertIn("Song Stems on the GPU needs Vulkan", said)
        self.assertIn("then Set Up GPU again:", said)
        self.assertEqual(wrong.status, 2)
        self.assertEqual(none.status, 1)
        self.assertIn("No GPU found", none.output.text())
        self.assertEqual(sorted(os.listdir(self.stems)), ["bin", "drm", "gpu.sh", "pci", "rs-stems"])  # nothing downloaded

    def test_a_system_without_cuda_is_offered_the_download(self):
        run = self.run_it([])
        self.assertEqual(run.status, gpu.NEEDS_DOWNLOAD)
        self.assertIn("sudo pacman -S cuda cudnn", run.output.text())
        self.assertIn("with the app's words: 1, in 60 columns", run.output.text())
        run = self.run_it(["--download"])
        self.assertEqual(run.status, 0)
        self.assertIn("  nvidia.whl\n##########  100.0%\nDone", run.output.text())
        self.assertNotIn("10.0%", run.output.text())
        self.assertEqual(gpu.set_up(self.stems), "CUDA 13, with NVIDIA's copies of CUDA and cuDNN")
        self.assertEqual(self.run_it(["--remove"]).status, 0)
        self.assertIsNone(gpu.set_up(self.stems))

    def test_the_helpers_gpu_sh_on_a_system_without_cuda(self):
        """stems/gpu.sh itself, for an RTX 2080 Ti where the loader has no CUDA: it says what to install, in the app's
        words or a terminal's, and ends with NEEDS_DOWNLOAD before it downloads anything."""
        bin_ = os.path.join(self.stems, "bin")
        os.makedirs(bin_)
        for name, text in (("nvidia-smi", 'case "$*" in *compute_cap*) echo "NVIDIA GeForce RTX 2080 Ti, 595.71.05, 7.5" ;;'
                                          ' *) echo "NVIDIA GeForce RTX 2080 Ti" ;; esac'),
                           ("ldconfig", "exit 0"), ("curl", "exit 1"), ("rs-stems", "exit 1")):
            with open(os.path.join(self.stems if name == "rs-stems" else bin_, name), "w") as f:
                f.write("#!/bin/sh\n" + text + "\n")
            os.chmod(os.path.join(self.stems if name == "rs-stems" else bin_, name), 0o755)
        shutil.copy(os.path.join(HERE, "..", "..", "stems", gpu.SCRIPT), self.stems)
        path = {"PATH": bin_ + os.pathsep + os.environ.get("PATH", "")}
        with unittest.mock.patch.dict(os.environ, path):
            run = self.run_it([])
        said = run.output.text()
        self.assertEqual(run.status, gpu.NEEDS_DOWNLOAD, said)
        self.assertIn("libcudnn.so.9: not found", said)
        self.assertIn("then Set Up GPU again:", said)
        self.assertIn("  Download NVIDIA's Copies", said)
        self.assertNotIn("--download", said)
        terminal = subprocess.run(["sh", os.path.join(self.stems, gpu.SCRIPT)], env=dict(os.environ, **path),
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertEqual(terminal.returncode, gpu.NEEDS_DOWNLOAD, terminal.stdout)
        self.assertIn("then run this again:", terminal.stdout)
        self.assertIn(gpu.SCRIPT + " --download", terminal.stdout)
        self.assertEqual(sorted(os.listdir(self.stems)), ["bin", "gpu.sh", "rs-stems"])  # nothing downloaded

    def test_the_helpers_gpu_sh_through_vulkan(self):
        """stems/gpu.sh itself, through Vulkan, with stand-ins for the download, the loader and the helper: kept where the
        model goes to a GPU with the game on one, and not set up where the only GPU is built into the processor; a GPU
        the kernel has and Vulkan hasn't is named, with why where the Vulkan loader said its driver didn't load."""
        bin_ = os.path.join(self.stems, "bin")
        os.makedirs(bin_)
        wheel = os.path.join(self.stems, "webgpu.whl")
        with zipfile.ZipFile(wheel, "w") as z:
            z.writestr("onnxruntime_ep_webgpu/libonnxruntime_providers_webgpu.so", "plugin")
        # the helper: on the GPU the game doesn't draw with (it takes the one RS_STEMS_SPARE names), else, with no game,
        # on the GPU; with the game on the only one, on the CPU; where Vulkan has none, on the CPU, for the reason
        # RS_STEMS_NO_VK gives.
        # It says the GPUs Vulkan has (RS_STEMS_VK's), and the Vulkan loader its errors (RS_STEMS_LOADER's), where
        # VK_LOADER_DEBUG asks for them.
        helper = ('[ -n "$RS_STEMS_VK" ] && echo "rs-stems: Vulkan\'s GPUs: $RS_STEMS_VK" >&2\n'
                  '[ "$VK_LOADER_DEBUG" = error ] && [ -n "$RS_STEMS_LOADER" ] && printf "%s\\n" "$RS_STEMS_LOADER" >&2\n'
                  '[ -n "$RS_STEMS_NO_VK" ] && echo "model loaded in 1.0 s, on the CPU (not the GPU: $RS_STEMS_NO_VK)" &&'
                  ' exit 0\n'
                  'case "$RS_STEMS_GAME_PCI" in\n'
                  '  "") echo "model loaded in 1.0 s, on the GPU: Test GPU" ;;\n'
                  '  "$RS_STEMS_SPARE") echo "model loaded in 1.0 s, on the CPU (it is the game\'s)" ;;\n'
                  '  *) [ -n "$RS_STEMS_SPARE" ] && echo "model loaded in 1.0 s, on the GPU: $RS_STEMS_SPARE" ||'
                  ' echo "model loaded in 1.0 s, on the CPU (it is the game\'s)" ;;\n'
                  'esac')
        for name, text in (("nvidia-smi", "exit 9"), ("sha256sum", "cat >/dev/null"),
                           ("ldconfig", 'echo "  libvulkan.so.1 (libc6,x86-64) => /usr/lib/libvulkan.so.1"'),
                           ("curl", 'while [ "$1" != -o ]; do shift; done; cp "%s" "$2"' % wheel), ("rs-stems", helper)):
            where = self.stems if name == "rs-stems" else bin_
            with open(os.path.join(where, name), "w") as f:
                f.write("#!/bin/sh\n" + text + "\n")
            os.chmod(os.path.join(where, name), 0o755)
        shutil.copy(os.path.join(HERE, "..", "..", "stems", gpu.SCRIPT), self.stems)
        path = bin_ + os.pathsep + os.environ.get("PATH", "")
        # an AMD card and Intel's built in: with the game on either, the helper has the other
        two = self.drm(("card0", "0000:03:00.0", "0x1002"), ("card1", "0000:00:02.0", "0x8086"))
        with unittest.mock.patch.dict(os.environ, {"PATH": path, "RS_STEMS_DRM": two, "RS_STEMS_SPARE": "0000:00:02.0",
                                                   "RS_STEMS_VK": "0000:00:02.0 0000:03:00.0"}):
            run = self.run_it(["--vulkan"])
        said = run.output.text()
        self.assertEqual(run.status, 0, said)
        self.assertIn("  the game on AMD (0000:03:00.0): on the GPU: 0000:00:02.0", said)
        self.assertIn("Done: Song Stems separates as above", said)
        self.assertNotIn("Vulkan doesn't list", said)  # (each one listed)
        self.assertEqual(gpu.set_up(self.stems), gpu.VULKAN)
        # an AMD card without its Vulkan driver beside an NVIDIA card: set up on the NVIDIA card, and the AMD card named
        shutil.rmtree(os.path.join(self.stems, "gpu"))
        shutil.rmtree(os.path.join(self.stems, "drm"))
        mixed = self.drm(("card0", "0000:03:00.0", "0x1002"), ("card1", "0000:04:00.0", "0x10de"))
        with unittest.mock.patch.dict(os.environ, {"PATH": path, "RS_STEMS_DRM": mixed, "RS_STEMS_SPARE": "0000:04:00.0",
                                                   "RS_STEMS_VK": "0000:04:00.0"}):
            run = self.run_it(["--vulkan"])
        said = run.output.text()
        self.assertEqual(run.status, 0, said)
        self.assertIn("Vulkan doesn't list the AMD GPU (0000:03:00.0), so Song Stems can't separate there.", said)
        self.assertNotIn("the NVIDIA GPU (0000:04:00.0)", said)
        self.assertNotIn("rs-stems: Vulkan's GPUs", said)
        self.assertIn("Done: Song Stems separates as above", said)
        # the same, where the loader says that the AMD driver didn't load, as a library it needs is missing: that is
        # said instead, with the update the system has (os-release). (The loader's words as VK_LOADER_DEBUG=error has
        # them from loader 1.4.309 on, from a run with a driver made to miss its library; before them a driver of AMD's
        # whose own file is gone, which is not the reason; after them Dawn's, in words of its own.)
        loader = ("[Vulkan Loader] ERROR:          /usr/lib/amdvlk64.so: cannot open shared object file: No such file "
                  "or directory\n"
                  "[Vulkan Loader] ERROR | DRIVER: loader_icd_scan: Failed loading library associated with ICD JSON "
                  "/usr/lib/amdvlk64.so. Ignoring this JSON\n"
                  "[Vulkan Loader] ERROR:          libLLVM.so.23.1: cannot open shared object file: No such file or "
                  "directory\n"
                  "[Vulkan Loader] ERROR | DRIVER: loader_icd_scan: Failed loading library associated with ICD JSON "
                  "libvulkan_radeon.so. Ignoring this JSON\n"
                  "Warning: libLLVM.so.23.1: cannot open shared object file: No such file or directory\n"
                  "Warning: loader_icd_scan: Failed loading library associated with ICD JSON libvulkan_radeon.so. "
                  "Ignoring this JSON")
        systems = {"arch": ("ID=arch\n", "That usually means the system was only partly updated: update all of it "
                                         "(sudo pacman -Syu), then Set Up GPU again."),
                   "bazzite": ('ID=bazzite\nID_LIKE="fedora"\nOSTREE_VERSION=\'45.20261125\'\n',
                               "Update the system (rpm-ostree upgrade, then restart), then Set Up GPU again.")}
        for system, (release, update) in systems.items():
            with open(os.path.join(self.stems, "os-release"), "w") as f:
                f.write(release)
            shutil.rmtree(os.path.join(self.stems, "gpu"))
            with unittest.mock.patch.dict(os.environ, {"PATH": path, "RS_STEMS_DRM": mixed,
                                                       "RS_STEMS_SPARE": "0000:04:00.0", "RS_STEMS_VK": "0000:04:00.0",
                                                       "RS_STEMS_LOADER": loader,
                                                       "RS_STEMS_OS_RELEASE": os.path.join(self.stems, "os-release")}):
                os.environ.pop("VK_LOADER_DEBUG", None)
                run = self.run_it(["--vulkan"])
            said = run.output.text()
            self.assertEqual(run.status, 0, said)
            self.assertIn("Vulkan doesn't list the AMD GPU (0000:03:00.0): its driver, libvulkan_radeon.so, is "
                          "installed but can't load, as libLLVM.so.23.1 is missing. " + update, said)
            self.assertNotIn("so Song Stems can't separate there", said)
            self.assertNotIn("Vulkan Loader", said)
            self.assertNotIn("amdvlk", said)
            self.assertEqual(said.count("libvulkan_radeon.so"), 1, said)
        # the only GPU, built in: it takes the model without the game, but not with it, so gpu/ goes again
        shutil.rmtree(os.path.join(self.stems, "gpu"))
        shutil.rmtree(os.path.join(self.stems, "drm"))
        one = self.drm(("card0", "0000:00:02.0", "0x8086"))
        with unittest.mock.patch.dict(os.environ, {"PATH": path, "RS_STEMS_DRM": one, "RS_STEMS_SPARE": ""}):
            run = self.run_it(["--vulkan"])
        said = run.output.text()
        self.assertEqual(run.status, 1, said)
        self.assertIn("  the game on Intel (0000:00:02.0): on the CPU (it is the game's)", said)
        self.assertIn("Not set up: the GPU takes the model, but it is built into the processor", said)
        self.assertFalse(gpu.set_up(self.stems))
        self.assertFalse(os.path.exists(os.path.join(self.stems, "gpu")))
        # the only GPU an AMD card whose driver didn't load, where Vulkan doesn't start or has only lavapipe: the
        # loader's reason is why. In the words of loader 1.4.309 on (another error than a missing library: said as it
        # is), of loaders before 1.3.211 (whose 32-bit drivers are no news), and none at all (then the drivers are
        # missing, or don't load)
        shutil.rmtree(os.path.join(self.stems, "drm"))
        amd = self.drm(("card0", "0000:03:00.0", "0x1002"))
        with open(os.path.join(self.stems, "os-release"), "w") as f:
            f.write("ID=arch\n")
        start, lavapipe = "Vulkan doesn't start", "Vulkan has no GPU, only llvmpipe (LLVM 23.1.5, 256 bits)"
        missing = ("[Vulkan Loader] ERROR:          libLLVM.so.23.1: cannot open shared object file: No such file or "
                   "directory\n"
                   "[Vulkan Loader] ERROR | DRIVER: loader_icd_scan: Failed loading library associated with ICD JSON "
                   "libvulkan_radeon.so. Ignoring this JSON")
        is_missing = ("Vulkan doesn't list the AMD GPU (0000:03:00.0): its driver, libvulkan_radeon.so, is installed "
                      "but can't load, as libLLVM.so.23.1 is missing.")
        no_driver = ("Vulkan has no driver for the GPU: install your distribution's Mesa Vulkan drivers (on Arch, "
                     "vulkan-radeon or vulkan-intel), then Set Up GPU again.")
        cases = ((start,
                  "[Vulkan Loader] ERROR:          /usr/lib/libvulkan_radeon.so: undefined symbol: vk_test\n"
                  "[Vulkan Loader] ERROR | DRIVER: loader_icd_scan: Failed loading library associated with ICD JSON "
                  "/usr/lib/libvulkan_radeon.so. Ignoring this JSON\n"
                  "[Vulkan Loader] ERROR | DRIVER: vkCreateInstance: Found no drivers!",
                  "Vulkan doesn't list the AMD GPU (0000:03:00.0): its driver, libvulkan_radeon.so, didn't load "
                  "(/usr/lib/libvulkan_radeon.so: undefined symbol: vk_test). Update the whole system (sudo pacman "
                  "-Syu), or install the driver again, then Set Up GPU again."),
                 (start,
                  "ERROR:             libLLVM-15.so.1: cannot open shared object file: No such file or directory\n"
                  "ERROR | DRIVER:   loader_icd_scan: Failed to add ICD JSON "
                  "/usr/lib/x86_64-linux-gnu/libvulkan_radeon.so.  Skipping ICD JSON.\n"
                  "ERROR | DRIVER:   loader_icd_scan: Failed to add ICD JSON "
                  "/usr/lib/i386-linux-gnu/libvulkan_radeon.so.  Skipping ICD JSON.\n"
                  "ERROR | DRIVER:   vkCreateInstance: Found no drivers!",
                  "Vulkan doesn't list the AMD GPU (0000:03:00.0): its driver, libvulkan_radeon.so, is installed but "
                  "can't load, as libLLVM-15.so.1 is missing."),
                 (start, "",
                  "Vulkan doesn't start: its driver for the GPU is missing or doesn't load. Install your "
                  "distribution's Mesa Vulkan drivers (on Arch, vulkan-radeon or vulkan-intel), or, where they are "
                  "installed, update the whole system (sudo pacman -Syu), then Set Up GPU again."),
                 (lavapipe, missing, is_missing),
                 (lavapipe, "", no_driver),
                 # (a loader before 1.3.211 names the 32-bit driver, whose reason it keeps to itself: no news, so the
                 # driver is as good as missing)
                 (lavapipe,
                  "ERROR | DRIVER:   loader_icd_scan: Failed to add ICD JSON "
                  "/usr/lib/i386-linux-gnu/libvulkan_radeon.so.  Skipping ICD JSON.",
                  no_driver))
        for no_vk, loader, why in cases:
            with unittest.mock.patch.dict(os.environ, {"PATH": path, "RS_STEMS_DRM": amd, "RS_STEMS_SPARE": "",
                                                       "RS_STEMS_VK": "", "RS_STEMS_NO_VK": no_vk,
                                                       "RS_STEMS_LOADER": loader,
                                                       "RS_STEMS_OS_RELEASE": os.path.join(self.stems, "os-release")}):
                os.environ.pop("VK_LOADER_DEBUG", None)
                run = self.run_it(["--vulkan"])
            said = run.output.text()
            self.assertEqual(run.status, 1, said)
            self.assertIn(why, said)
            self.assertEqual(why == no_driver, no_driver in said, said)
            self.assertNotIn("ERROR", said)
            self.assertNotIn("i386", said)
            self.assertFalse(os.path.exists(os.path.join(self.stems, "gpu")))
        # an AMD card Vulkan lists, beside a server's display (ASPEED's) and a virtual machine's GPU, which Vulkan
        # lists by the PCI device its virtio device is on: neither is named as one Vulkan doesn't list
        shutil.rmtree(os.path.join(self.stems, "drm"))
        others = self.drm(("card0", "0000:03:00.0", "0x1002"), ("card1", "0000:05:00.0", "0x1a03"),
                          ("card2", "0000:00:02.0/virtio0", "0x1af4"))
        with unittest.mock.patch.dict(os.environ, {"PATH": path, "RS_STEMS_DRM": others,
                                                   "RS_STEMS_SPARE": "0000:03:00.0",
                                                   "RS_STEMS_VK": "0000:03:00.0 0000:00:02.0"}):
            run = self.run_it(["--vulkan"])
        said = run.output.text()
        self.assertEqual(run.status, 0, said)
        self.assertIn("GPUs: AMD (0000:03:00.0), A GPU (0000:05:00.0), A GPU (0000:00:02.0)", said)
        self.assertNotIn("Vulkan doesn't list", said)

    def test_the_helpers_gpu_sh_with_an_nvidia_driver_too_old_for_cuda(self):
        """An NVIDIA driver whose nvidia-smi gives the card's name but not its compute capability: told so, and not
        set up through Vulkan behind the player's back."""
        bin_ = os.path.join(self.stems, "bin")
        os.makedirs(bin_)
        for name, text in (("nvidia-smi", 'case "$*" in *compute_cap*) exit 2 ;; *) echo "GeForce GTX 980, 470.256.02" ;; '
                                          'esac'), ("curl", "exit 1"), ("rs-stems", "exit 1")):
            where = self.stems if name == "rs-stems" else bin_
            with open(os.path.join(where, name), "w") as f:
                f.write("#!/bin/sh\n" + text + "\n")
            os.chmod(os.path.join(where, name), 0o755)
        shutil.copy(os.path.join(HERE, "..", "..", "stems", gpu.SCRIPT), self.stems)
        with unittest.mock.patch.dict(os.environ, {"PATH": bin_ + os.pathsep + os.environ.get("PATH", "")}):
            run = self.run_it([])
        self.assertEqual(run.status, 1, run.output.text())
        self.assertIn("GeForce GTX 980, 470.256.02: an NVIDIA GPU, whose driver doesn't give its compute capability",
                      run.output.text())
        self.assertNotIn("Downloading", run.output.text())

    def test_stopping_it_stops_what_it_runs_and_tidies_up(self):
        run = self.run_it(["--wait"], stop_at="ready")  # (its sleep of 30 s goes with it, or this waits for it)
        self.assertTrue(run.stopped)
        self.assertNotEqual(run.status, 0)
        self.assertEqual(sorted(os.listdir(self.stems)), ["gpu", "gpu.sh"])  # gpu.new gone, the old gpu/ back


def window_toolkit():
    """GTK, where it is there and there is a display to make a window on."""
    if not (os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")):
        return None
    try:
        import gi
        gi.require_version("Gtk", "3.0")
        from gi.repository import Gtk
        return Gtk if Gtk.init_check(None)[0] else None
    except (ImportError, ValueError):
        return None


class TheWindow(Folders):
    def setUp(self):
        super().setUp()
        self.Gtk = window_toolkit()
        if not self.Gtk:
            self.skipTest("needs GTK 3 (PyGObject) and a display")
        import app
        self.app = app
        st = self.store("[Custom Tunings]\nB Standard = -5 -5 -5 -5 -5 -5\n")
        for m in catalog.MODS:
            st.toggle(m[1], True)
        self.window = app.App(st, library.ModsLibrary("", lambda: False))
        self.window.show_all()
        self.pump()

    def tearDown(self):
        if getattr(self, "window", None):
            self.window.destroy()
            self.pump()
        super().tearDown()

    def pump(self):
        while self.Gtk.events_pending():
            self.Gtk.main_iteration()

    def labels(self, widget=None):
        """Every text the window shows."""
        out, todo = [], [widget or self.window]
        while todo:
            w = todo.pop()
            if isinstance(w, self.Gtk.Label):
                out.append(w.get_text())
            if isinstance(w, self.Gtk.Container):
                todo += w.get_children()
        return out

    def test_every_page_with_every_mod_on(self):
        w = self.window
        for name, _, mod_keys, _ in catalog.CATEGORIES:
            w.page = name
            w.show_page()
            self.pump()
            shown = self.labels(w.scroller)
            for key in mod_keys:
                m = catalog.mod(key)
                self.assertIn(m[0], shown, key)
                self.assertTrue(w.rows[key][1].get_active(), key)
                # its settings and keys are under it, but for a mod Linux has not got, which says so instead
                under = w.rows[key][0].get_children()
                has = hasattr(w, "settings_" + key) or catalog.keybinds_of(key)
                self.assertEqual(bool(under), bool(has) and key not in catalog.NOT_ON_LINUX, key)
                if key in catalog.NOT_ON_LINUX:
                    self.assertIn(catalog.NOT_ON_LINUX[key], shown)
            self.assertEqual(w.badges[name].get_text(), str(len(mod_keys)))
        w.page = self.app.KEYBINDINGS
        w.show_page()
        self.pump()
        self.assertEqual(len(w.key_buttons), len(catalog.MOD_KEYBINDS) + len(catalog.AUDIO_KEYBINDS))
        self.assertIn("Camera Zoom", self.labels(w.scroller))
        # a classic scrollbar: GTK 3's overlay one couldn't be grabbed once a page had replaced another
        self.assertFalse(w.scroller.get_overlay_scrolling())

    def test_a_switch_a_key_a_search_and_a_change_made_elsewhere(self):
        w, st = self.window, self.window.store
        w.page = "Highway & Neck"
        w.show_page()
        self.pump()
        under, switch = w.rows["CameraDirector"]
        self.assertTrue(under.get_children())
        switch.set_active(False)
        self.pump()
        self.assertEqual(st.value(catalog.TOGGLES, "CameraDirector"), "off")
        self.assertFalse(under.get_children())            # its settings are gone with it
        self.assertEqual(w.badges["Highway & Neck"].get_text(), str(len(catalog.category_mods("Highway & Neck")) - 1))
        switch.set_active(True)
        self.pump()
        button = next(b for b, section, key, _ in w.key_buttons if key == "CameraZoomKey")
        self.assertEqual(button.get_label(), "K")
        button.clicked()
        self.assertEqual(button.get_label(), "Press a key\u2026")

        class Press:
            def __init__(self, code):
                self.hardware_keycode = code + 8
        self.assertTrue(w.on_key(w, Press(125)))           # a key the mods have no name for
        self.assertEqual(button.get_label(), "Key not supported")
        w.on_key(w, Press(1))                              # Escape: as it was
        self.assertEqual((button.get_label(), st.value(catalog.KEYBINDS, "CameraZoomKey")), ("K", "K"))
        button.clicked()
        w.on_key(w, Press(36))                             # the J key's place: the Camera Reset key's too
        self.assertEqual((button.get_label(), st.value(catalog.KEYBINDS, "CameraZoomKey")), ("J", "J"))
        self.assertTrue(button.get_style_context().has_class("conflict"))
        self.assertFalse(w.on_key(w, Press(36)))           # no field is waiting: the key is the window's
        button.clicked()
        w.on_key(w, Press(14))                             # Backspace clears
        self.assertEqual((button.get_label(), st.ini.value(catalog.KEYBINDS, "CameraZoomKey")), ("None", ""))
        w.search.set_text("lyrics")
        self.pump()
        self.assertEqual(list(w.rows), ["Lyrics"])
        self.assertIn("Not on Linux yet: Auto Tune Song, Fast Song Scan, Fast Profile Load/Save.", self.labels(w.scroller))
        w.search.set_text("")
        self.pump()
        # the file changed by another hand (the game, an editor) is read again
        with open(st.ini_path, "a") as f:
            f.write("\n[Toggle Switches]\nFretless = off\n")
        os.utime(st.ini_path, (time.time() + 3, time.time() + 3))
        w.tick()
        self.pump()
        self.assertFalse(w.rows["Fretless"][1].get_active())
        self.assertEqual(w.status_label.get_text(), "RSMods.ini changed outside the app; reloaded")

    def test_a_list_that_grows_and_a_number(self):
        w, st = self.window, self.window.store
        w.page = "Songs & Lists"
        w.show_page()
        self.pump()
        self.assertIn("B1 E2 A2 D3 F#3 B3", self.labels(w.rows["CustomTunings"][0]))
        st.set_entries(catalog.CUSTOM_TUNINGS, st.entries(catalog.CUSTOM_TUNINGS) + [("Open C", "-4 -2 -2 0 1 0")])
        w.rebuild("CustomTunings")
        self.pump()
        self.assertIn("C2 G2 C3 G3 C4 E4", self.labels(w.rows["CustomTunings"][0]))
        row = w.number_field("Rewind By", "RewindBy", 0, 120, 0.5, "seconds", 1000)
        self.assertEqual(row.spin.get_value(), 5.0)
        row.spin.set_value(7.5)
        self.assertEqual(st.value(catalog.SETTINGS, "RewindBy"), "7500")

    def click(self, widget, title):
        found, todo = [], [widget]
        while todo:
            w = todo.pop()
            if isinstance(w, self.Gtk.Button) and w.get_label() == title:
                found.append(w)
            if isinstance(w, self.Gtk.Container):
                todo += w.get_children()
        self.assertEqual(len(found), 1, title)
        found[0].clicked()
        self.pump()

    def wait_for(self, shown, widget):
        until = time.monotonic() + 10
        while shown not in self.labels(widget) and time.monotonic() < until:
            self.pump()
            time.sleep(0.02)
        self.assertIn(shown, self.labels(widget))

    def test_song_stems_sets_up_the_gpu(self):
        w = self.window
        stems = os.path.join(self.home, "stems")
        os.makedirs(stems)
        for name, text in (("rs-stems", "#!/bin/sh\n"), (gpu.SCRIPT, FAKE_GPU_SH)):
            with open(os.path.join(stems, name), "w") as f:
                f.write(text)
        os.chmod(os.path.join(stems, "rs-stems"), 0o755)
        w.nvidia = "Test GPU"
        w.page = next(name for name, _, mod_keys, _ in catalog.CATEGORIES if "SongStems" in mod_keys)
        w.show_page()
        self.pump()
        under = w.rows["SongStems"][0]
        self.assertIn("Separates on the CPU. The Test GPU does a song in seconds, once it is set up.", self.labels(under))
        self.assertIn(captions.STEMS_GPU, self.labels(under))
        # without the system's CUDA: what gpu.sh said, and the download offered
        self.click(under, "Set Up GPU")
        self.wait_for("That didn't work. What it said:", under)
        buf = w.gpu_view.get_buffer()
        self.assertIn("sudo pacman -S cuda cudnn", buf.get_text(buf.get_start_iter(), buf.get_end_iter(), False))
        self.assertFalse(w.gpu_view.get_parent().get_overlay_scrolling())
        self.assertEqual(w.status_label.get_text(), "The GPU isn't set up")
        self.click(under, "Download NVIDIA's Copies")
        self.wait_for("Separates on the GPU: CUDA 13, with NVIDIA's copies of CUDA and cuDNN.", under)
        self.assertIsNone(w.gpu_view)  # (what it said goes once it has worked)
        self.assertNotIn(captions.STEMS_GPU, self.labels(under))
        self.click(under, "Remove")
        self.wait_for(captions.STEMS_GPU, under)
        self.assertFalse(os.path.exists(os.path.join(stems, "gpu")))
        # without an NVIDIA GPU, an AMD or Intel one through Vulkan: one GPU, or one of two
        w.nvidia, w.gpus = "", ["AMD"]
        w.rebuild("SongStems")
        self.pump()
        self.assertIn("Separates on the CPU. It can separate on the GPU through Vulkan, once it is set up.",
                      self.labels(under))
        w.gpus = ["AMD", "Intel"]
        w.rebuild("SongStems")
        self.pump()
        self.assertIn("Separates on the CPU. It can separate on a GPU through Vulkan, once it is set up.",
                      self.labels(under))
        self.assertIn(captions.STEMS_GPU_VULKAN, self.labels(under))
        self.click(under, "Set Up GPU")
        self.wait_for("Separates on the GPU: %s." % gpu.VULKAN, under)
        self.assertIsNotNone(w.gpu_view)  # (what it said stays: where the model goes, with the game on each GPU)
        # set up for Vulkan, with the game's GPU the only one: its check said that one can be shared
        for w.nvidia, w.gpus in (("", ["AMD"]), ("Test GPU", ["NVIDIA"]), ("Test GPU", [])):
            w.rebuild("SongStems")
            self.pump()
            self.assertIn("Separates on the GPU: %s." % gpu.VULKAN, self.labels(under))
        w.nvidia, w.gpus = "", ["AMD"]
        w.rebuild("SongStems")
        self.pump()
        self.click(under, "Remove")
        self.wait_for("Separates on the CPU. It can separate on the GPU through Vulkan, once it is set up.", under)
        # and where there is no GPU to use, only why it separates on the CPU
        w.gpus = []
        w.rebuild("SongStems")
        self.pump()
        self.assertIn(captions.STEMS_NO_GPU, self.labels(under))


if __name__ == "__main__":
    unittest.main()
