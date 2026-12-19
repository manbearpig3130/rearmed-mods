"""RSMods.ini in the game folder. Every change is saved at once, as in the Windows GUI; the mods pick it up while
the game runs. Changes made elsewhere (a text editor, the game writing its default file) are read back. The Mac
app's SettingsStore.swift, without what is the Mac's (Tone Host, Song Stems). Each edition of RS Re-ARMed has its own
game folder and RSMods.ini: the Mac game's in <home>/game, Learn & Play's in <home>/learn-play/game.
"""
import math
import os
import threading

import backups
import catalog
import keys
import library
from ini import IniDocument


def default_home():
    """RS Re-ARMed's folder on Linux."""
    if os.environ.get("RS_NATIVE_HOME"):
        return os.path.abspath(os.environ["RS_NATIVE_HOME"])
    data = os.environ.get("XDG_DATA_HOME") or os.path.join(os.path.expanduser("~"), ".local", "share")
    return os.path.join(data, "rs-rearmed")


def default_game_folder():
    """The Mac game's folder; Learn & Play's when only Learn & Play is installed (Steam sells the Mac game no more), and
    on arm64 Linux, where RS Re-ARMed is Learn & Play alone."""
    home = default_home()
    mac, learn_play = os.path.join(home, "game"), os.path.join(home, "learn-play", "game")
    if not library.mac_game_here():
        return learn_play
    return learn_play if not os.path.isdir(mac) and os.path.isdir(learn_play) else mac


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
        self.unreadable = False  # RSMods.ini is there but couldn't be read: nothing is saved over it
        self.reloads = 0         # the times the file was read: here, or by a change that read it first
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
            v = float(self.value(section or catalog.SETTINGS, key))
        except ValueError:
            return 0.0
        return v / scale if math.isfinite(v) else 0.0  # (nan, inf: no number the mods read, so 0)

    def set_number(self, key, v, scale=1.0, section=None):
        n = v * scale  # (rounded half away from zero, as the Mac's .rounded(): Python's round() takes a half to even)
        self.set(section or catalog.SETTINGS, key, str(int(math.copysign(math.floor(abs(n) + 0.5), n))))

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
        """Backs up the profiles of both editions (each into its own game folder; on arm64 Linux Learn & Play's alone)
        off the main thread: when the app opens with Backup Profile on, and with Back Up Now. DONE(status) is called on
        that thread when it is over."""
        if not even_if_off and not self.is_on("BackupProfile"):
            return
        try:
            keep = int(self.value(catalog.GUI_SETTINGS, "NumberOfBackups"))
        except ValueError:
            keep = 50
        mac = (os.path.join(self.home, "game"),) if library.mac_game_here() else ()  # (a game/ on arm64 is none of its)
        folders = [f for f in mac + (self.learn_play_folder,) if os.path.isdir(f)]

        def work():
            failed, made = [], []
            for folder in folders:
                made += backups.back_up(folder, keep, failed=failed)
            found = any(backups.save_folders(backups.steam_folder_of(f)) for f in folders)
            if failed:
                status = "Couldn't back up the profiles: %s" % failed[0]
            elif made:
                status = "Backed up the profiles (%d save folder%s)" % (len(made), "" if len(made) == 1 else "s")
            elif not found:
                status = "No profiles found to back up"
            else:
                status = "The profiles haven't changed since their last backup"
            if done:
                done(status)
        threading.Thread(target=work, daemon=True).start()

    # --- the game folder ---
    @property
    def home(self):
        """RS Re-ARMed's folder: the Mac game is in its game/, Learn & Play in its learn-play/game/."""
        parent = os.path.dirname(self.game_folder)
        return os.path.dirname(parent) if os.path.basename(parent) == "learn-play" else parent

    @property
    def learn_play_folder(self):
        return os.path.join(self.home, "learn-play", "game")

    @property
    def is_learn_play(self):
        return os.path.basename(os.path.dirname(self.game_folder)) == "learn-play"

    @property
    def has_learn_play(self):
        return os.path.isdir(self.learn_play_folder)

    def show_learn_play(self, on):
        """The edition shown: Learn & Play's game folder, or the Mac game's."""
        self.use(self.learn_play_folder if on else os.path.join(self.home, "game"))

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
        self.unreadable = False
        self.reloads += 1
        if not self.folder_exists:
            self.ini = IniDocument()
            self.last_modified = None
            self.problem = "The game folder wasn't found. Install RS Re-ARMed, or choose its folder."
            return
        try:
            with open(self.ini_path, encoding="utf-8", errors="replace") as f:
                self.ini = IniDocument(f.read())
            self.status = "Loaded RSMods.ini"
        except FileNotFoundError:
            self.ini = IniDocument()
            self.status = "No RSMods.ini yet: it is created when you change a setting"
        except OSError as e:  # (not permitted, a folder of that name, a disk error): a save would lose what it holds
            self.ini = IniDocument()
            self.unreadable = True
            self.problem = "Couldn't read RSMods.ini: %s" % (e.strerror or e)
        self.last_modified = self._modified()

    def _readable(self):
        try:
            with open(self.ini_path, "rb") as f:
                f.read()
            return True
        except OSError:
            return False

    def reload_if_changed(self):
        """1 when the file was read again. One that couldn't be read is tried each time: putting its permissions
        right leaves its modification time as it was."""
        date = self._modified()
        if date == self.last_modified and not (self.unreadable and self._readable()):
            return False
        self.reload()
        if date is not None:
            self.status = "RSMods.ini changed outside the app; reloaded"
        return True

    def save(self):
        if not self.folder_exists:
            self.problem = "Not saved: the game folder wasn't found."
            return
        if self.unreadable:  # the problem says why
            self.status = "Not saved: RSMods.ini couldn't be read."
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
