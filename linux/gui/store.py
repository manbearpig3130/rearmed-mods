"""RSMods.ini in the game folder. Every change is saved at once, as in the Windows GUI; the mods pick it up while
the game runs. Changes made elsewhere (a text editor, the game writing its default file) are read back. The Mac
app's SettingsStore.swift, without what is the Mac's (Learn & Play's folder, Tone Host, Song Stems).
"""
import os
import threading

import backups
import catalog
import keys
from ini import IniDocument


def default_home():
    """RS Re-ARMed's folder on Linux."""
    if os.environ.get("RS_NATIVE_HOME"):
        return os.path.abspath(os.environ["RS_NATIVE_HOME"])
    data = os.environ.get("XDG_DATA_HOME") or os.path.join(os.path.expanduser("~"), ".local", "share")
    return os.path.join(data, "rs-rearmed")


def default_game_folder():
    return os.path.join(default_home(), "game")


def prefs_path():
    config = os.environ.get("XDG_CONFIG_HOME") or os.path.join(os.path.expanduser("~"), ".config")
    return os.path.join(config, "rearmed-mods", "app.ini")


class Prefs:
    """What the app itself remembers (the Mac app's defaults): the game folder chosen, the enumeration mode."""

    def __init__(self, path=None):
        self.path = path or prefs_path()
        try:
            with open(self.path, encoding="utf-8") as f:
                self.doc = IniDocument(f.read())
        except OSError:
            self.doc = IniDocument()

    def get(self, key):
        return self.doc.value("App", key)

    def set(self, key, value):
        self.doc.set("App", key, value)
        try:
            os.makedirs(os.path.dirname(self.path), exist_ok=True)
            with open(self.path, "w", encoding="utf-8") as f:
                f.write(self.doc.text if self.doc.text.endswith("\n") else self.doc.text + "\n")
        except OSError:
            pass


class SettingsStore:
    def __init__(self, game_folder=None, prefs=None):
        self.prefs = prefs or Prefs()
        self.game_folder = os.path.abspath(game_folder or self.prefs.get("GameFolder") or default_game_folder())
        self.ini = IniDocument()
        self.status = ""
        self.problem = None
        self.last_modified = None
        self.reload()

    @property
    def ini_path(self):
        return os.path.join(self.game_folder, "RSMods.ini")

    @property
    def folder_exists(self):
        return os.path.isdir(self.game_folder)

    # --- values ---
    def value(self, section, key):
        v = self.ini.value(section, key)
        return v if v is not None else catalog.DEFAULTS.get(section, {}).get(key, "")

    def set(self, section, key, value):
        self.reload_if_changed()  # the game writes the file too: a key press in the last second is not to be lost
        if self.value(section, key) == value and self.ini.value(section, key) is not None:
            return
        self.ini.set(section, key, value)
        self.save()

    def entries(self, section):
        return self.ini.entries(section)

    def set_entries(self, section, entries):
        self.reload_if_changed()
        if [list(e) for e in self.ini.entries(section)] == [list(e) for e in entries]:
            return
        self.ini.set_entries(section, entries)
        self.save()

    def profile_tones(self):
        """The tones saved in the profiles, as the library lists them when the game starts (rearmed-mods/tones.txt
        in the game folder: "guitar" or "bass", a tab, the name): [(name, is a bass tone)]."""
        try:
            with open(os.path.join(self.game_folder, "rearmed-mods", "tones.txt"), encoding="utf-8") as f:
                text = f.read()
        except OSError:
            return []
        out = []
        for line in text.split("\n"):
            kind, tab, name = line.partition("\t")
            if tab and name:
                out.append((name, kind == "bass"))
        return out

    def is_on(self, key):
        m = catalog.mod(key)
        v = self.value(m[4] if m else catalog.TOGGLES, key).lower()
        if key == "CustomStringColors":
            return v == "2"  # 0 is off, and on Windows other values are other modes
        if key == "SeparateNoteColors":
            return v == "on" and self.value(catalog.SETTINGS, "SeparateNoteColorsMode") == "2"
        return v != "off" and v != ""

    def toggle(self, key, on):
        """A mod's switch. ForceReEnumeration holds its mode instead of "on": turning it on brings back the mode
        last chosen. CustomStringColors is 2 or 0, and separate note colors take two keys."""
        m = catalog.mod(key)
        section = m[4] if m else catalog.TOGGLES
        if key == "ForceReEnumeration":
            self.set(section, key, self.enumeration_mode if on else "off")
        elif key == "CustomStringColors":
            self.set(section, key, "2" if on else "0")
        elif key == "SeparateNoteColors":
            self.set(catalog.SETTINGS, "SeparateNoteColorsMode", "2" if on else "0")
            self.set(section, key, "on" if on else "off")
        else:
            self.set(section, key, "on" if on else "off")

    def color_value(self, section, key):
        """A color in the file (RRGGBB), or None while it has none: the game's own."""
        return self.value(section, key) or None

    @property
    def enumeration_mode(self):
        v = self.value(catalog.TOGGLES, "ForceReEnumeration").lower()
        if v in ("manual", "automatic"):
            return v
        return self.prefs.get("ForceReEnumerationMode") or "manual"

    @enumeration_mode.setter
    def enumeration_mode(self, mode):
        self.prefs.set("ForceReEnumerationMode", mode)
        if self.is_on("ForceReEnumeration"):
            self.set(catalog.TOGGLES, "ForceReEnumeration", mode)

    def number(self, key, scale=1.0, section=None):
        """A whole number of the file, as the field shows it (a value in milliseconds as seconds, with SCALE 1000)."""
        try:
            return float(self.value(section or catalog.SETTINGS, key)) / scale
        except ValueError:
            return 0.0

    def set_number(self, key, v, scale=1.0, section=None):
        self.set(section or catalog.SETTINGS, key, str(int(round(v * scale))))

    def duplicate_keys(self):
        """The bindings ("section/key") of keys bound to more than one action, of the mods that are on."""
        binds = [b for b in catalog.MOD_KEYBINDS + catalog.AUDIO_KEYBINDS if b[3] is None or self.is_on(b[3])]
        seen = {}
        for b in binds:
            c = keys.code(self.value(b[1], b[2]))
            if c is not None:
                seen[c] = seen.get(c, 0) + 1
        return {b[1] + "/" + b[2] for b in binds if seen.get(keys.code(self.value(b[1], b[2])), 0) > 1}

    # --- the profiles' backups ---
    @property
    def backups_folder(self):
        return os.path.join(self.game_folder, backups.ROOT_NAME)

    def back_up_profiles(self, even_if_off=False, done=None):
        """Backs up the profiles off the main thread: when the app opens with Backup Profile on, and with Back Up
        Now. DONE(status) is called on that thread when it is over."""
        if not even_if_off and not self.is_on("BackupProfile"):
            return
        try:
            keep = int(self.value(catalog.GUI_SETTINGS, "NumberOfBackups"))
        except ValueError:
            keep = 50
        folder = os.path.join(self.home, "game")

        def work():
            made = backups.back_up(folder, keep) if os.path.isdir(folder) else []
            status = ("Backed up the profiles (%d save folder%s)" % (len(made), "" if len(made) == 1 else "s") if made
                      else "The profiles haven't changed since their last backup")
            if done:
                done(status)
        threading.Thread(target=work, daemon=True).start()

    # --- the game folder ---
    @property
    def home(self):
        """RS Re-ARMed's folder: the game is in its game/."""
        return os.path.dirname(self.game_folder)

    @property
    def stems_installed(self):
        """Song Stems' helper is in RS Re-ARMed's folder (the Mac app's stemsInstalled)."""
        return os.access(os.path.join(self.home, "stems", "rs-stems"), os.X_OK)

    def use(self, folder):
        self.game_folder = os.path.abspath(folder)
        self.prefs.set("GameFolder", self.game_folder)
        self.reload()

    # --- the file ---
    def _modified(self):
        try:
            return os.stat(self.ini_path).st_mtime_ns
        except OSError:
            return None

    def reload(self):
        self.problem = None
        if not self.folder_exists:
            self.ini = IniDocument()
            self.last_modified = None
            self.problem = "The game folder wasn't found. Install RS Re-ARMed, or choose its folder."
            return
        try:
            with open(self.ini_path, encoding="utf-8", errors="replace") as f:
                self.ini = IniDocument(f.read())
            self.status = "Loaded RSMods.ini"
        except OSError:
            self.ini = IniDocument()
            self.status = "No RSMods.ini yet: it is created when you change a setting"
        self.last_modified = self._modified()

    def reload_if_changed(self):
        """1 when the file was read again."""
        date = self._modified()
        if date == self.last_modified:
            return False
        self.reload()
        if date is not None:
            self.status = "RSMods.ini changed outside the app; reloaded"
        return True

    def save(self):
        if not self.folder_exists:
            self.problem = "Not saved: the game folder wasn't found."
            return
        text = self.ini.text
        if not text.endswith("\n"):
            text += "\n"
        try:
            part = self.ini_path + ".rearmed-mods-app"
            with open(part, "w", encoding="utf-8") as f:
                f.write(text)
            os.replace(part, self.ini_path)
            self.last_modified = self._modified()
            self.problem = None
            self.status = "Saved. The game picks up changes while it runs."
        except OSError as e:
            self.problem = "Couldn't save RSMods.ini: %s" % (e.strerror or e)
