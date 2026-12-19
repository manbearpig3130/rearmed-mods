"""Installs the mods library the app carries (rearmed-mods.so, built by linux/build.sh) into RS Re-ARMed's mods
folders: <home>/mods for the Mac game, <home>/learn-play/mods for Learn & Play, the same file in both, for each
edition installed (on arm64 Linux, Learn & Play's alone: mac_game_here). RS Re-ARMed loads them at startup. The Mac
app's ModsLibrary.swift, without Song Stems' helper, which is a Mac program.
"""
import filecmp
import os
import platform
import re
import shutil
import subprocess

FILE_NAME = "rearmed-mods.so"
VERSION_MARKER = b"rearmed-mods-version:"
HERE = os.path.dirname(os.path.abspath(__file__))

# The machine: RS Re-ARMed runs the Mac game's x86-64 code as it is, so not on arm64 Linux ("aarch64": Linux's name for
# it; the Mac's is "arm64", where the tests run as on x86-64), whose RS Re-ARMed is Learn & Play alone
MACHINE = platform.machine()


def mac_game_here():
    """Whether RS Re-ARMed can have the Mac game on this machine: not on arm64 Linux, where it is Learn & Play alone."""
    return MACHINE != "aarch64"


# The states, as the Mac app's: (name, version or None)
NO_REARMED, NOT_INSTALLED, INSTALLED, UPDATE_AVAILABLE, NEWER_INSTALLED, NO_BUNDLED = (
    "noRearmed", "notInstalled", "installed", "updateAvailable", "newerInstalled", "noBundledLibrary")


def carried():
    """The library this app carries: beside the app (a packaged copy), or the build of the sources it is in."""
    for path in (os.path.join(HERE, FILE_NAME), os.path.join(HERE, "..", "..", "build", "linux", FILE_NAME)):
        if os.path.isfile(path):
            return os.path.abspath(path)
    return None


def version_of(path):
    """The version tag the library carries (rsm_version_tag in src/rsmods.c), or None."""
    try:
        with open(path, "rb") as f:
            data = f.read()
    except OSError:
        return None
    at = data.find(VERSION_MARKER)
    if at < 0:
        return None
    tail = data[at + len(VERSION_MARKER):at + len(VERSION_MARKER) + 32]
    return tail.split(b"\0", 1)[0].decode("utf-8", "replace")


def is_newer(version, other):
    """Versions are major.minor.patch (VERSION); one that doesn't parse is never newer."""
    if not version[:1].isdigit():
        return False
    key = lambda v: [int(p) if p.isdigit() else p for p in re.findall(r"\d+|\D+", v)]
    try:
        return key(version) > key(other)
    except TypeError:
        return False


# The programs of RS Re-ARMed on Linux: the Mac game's and Learn & Play's
PROGRAMS = ("rs-rearmed", "rs2014_lp")


def game_running():
    for name in PROGRAMS:
        try:
            if subprocess.run(["pgrep", "-x", name], stdout=subprocess.DEVNULL).returncode == 0:
                return True
        except OSError:
            return False
    return False


class ModsLibrary:
    def __init__(self, bundled=None, game_is_running=game_running):
        self.bundled = bundled if bundled is not None else carried()
        self.game_is_running = game_is_running
        self.state = (NOT_INSTALLED, None)
        self.message = None
        self.home = os.path.expanduser("~")

    @property
    def bundled_version(self):
        return version_of(self.bundled) if self.bundled else None

    def editions(self):
        """The installed editions' folders, each with its game/ and mods/: the Mac game's (but on arm64 Linux, where a
        game/ is no Mac game RS Re-ARMed runs), Learn & Play's."""
        editions = (self.home,) if mac_game_here() else ()
        editions += (os.path.join(self.home, "learn-play"),)
        return [e for e in editions if os.path.isdir(os.path.join(e, "game"))]

    def installed_path(self, edition=None):
        return os.path.join(edition or self.home, "mods", FILE_NAME)

    def _set_home(self, game_folder):
        parent = os.path.dirname(os.path.abspath(game_folder))
        self.home = os.path.dirname(parent) if os.path.basename(parent) == "learn-play" else parent

    def refresh(self, game_folder):
        self.message = None
        self._set_home(game_folder)
        editions = self.editions()
        if not editions:
            self.state = (NO_REARMED, None)
            return
        version = self.bundled_version
        if not self.bundled or not version:
            self.state = (NO_BUNDLED, None)
            return
        installed = [p for p in map(self.installed_path, editions) if os.path.isfile(p)]
        if not installed:
            self.state = (NOT_INSTALLED, None)
        elif len(installed) == len(editions) and all(filecmp.cmp(p, self.bundled, shallow=False) for p in installed):
            self.state = (INSTALLED, version)
        else:
            versions = [version_of(p) or "unknown" for p in installed]
            # never offered as an update, in any edition: it would put the older library over the newer
            newer = [v for v in versions if is_newer(v, version)]
            self.state = (NEWER_INSTALLED, newer[0]) if newer else (UPDATE_AVAILABLE, versions[0])

    def install(self, game_folder):
        self._set_home(game_folder)
        if not self.bundled:
            return
        if self.game_is_running():
            self.message = "Quit RS Re-ARMed first."
            return
        try:
            for edition in self.editions():
                target = self.installed_path(edition)
                os.makedirs(os.path.dirname(target), exist_ok=True)
                # a new file renamed over the old one, never a loaded library overwritten in place
                shutil.copyfile(self.bundled, target + ".new")
                os.chmod(target + ".new", 0o755)
                os.replace(target + ".new", target)
            result = "Installed. Start RS Re-ARMed to use the mods."
        except OSError as e:
            result = "Install failed: %s" % (e.strerror or e)
        self.refresh(game_folder)
        self.message = result

    def uninstall(self, game_folder):
        self._set_home(game_folder)
        if self.game_is_running():
            self.message = "Quit RS Re-ARMed first."
            return
        try:
            for edition in self.editions():
                if os.path.exists(self.installed_path(edition)):
                    os.remove(self.installed_path(edition))
            result = "Removed. RS Re-ARMed starts without the mods."
        except OSError as e:
            result = "Remove failed: %s" % (e.strerror or e)
        self.refresh(game_folder)
        self.message = result

    # What the bar says (the Mac app's LibraryBar)
    def title(self):
        name, v = self.state
        return {NO_REARMED: "RS Re-ARMed is not installed", NOT_INSTALLED: "The mods are not installed",
                INSTALLED: "Mods %s installed" % v, NEWER_INSTALLED: "Mods %s installed" % v,
                UPDATE_AVAILABLE: "Mods update: %s" % (self.bundled_version or ""),
                NO_BUNDLED: "This build of the app carries no mods library"}[name]

    def detail(self):
        name, v = self.state
        return {NO_REARMED: "Install RS Re-ARMed first; the mods run in it. (Or choose its game folder below.)",
                NOT_INSTALLED: "Install them into RS Re-ARMed's mods folder%s. The settings below work either way."
                % ("s" if len(self.editions()) > 1 else ""),
                INSTALLED: "RS Re-ARMed loads them at startup. Settings take effect while the game runs.",
                NEWER_INSTALLED: "That's newer than this app's %s, so the app leaves it in place." % (self.bundled_version or ""),
                UPDATE_AVAILABLE: "Installed: %s. Update to this app's version." % v,
                NO_BUNDLED: "Build the library with linux/build.sh, then open this app again."}[name]

    def kind(self):
        """"good", "action" or "warning": the bar's icon and colour."""
        name = self.state[0]
        return "good" if name in (INSTALLED, NEWER_INSTALLED) else "action" if name in (NOT_INSTALLED, UPDATE_AVAILABLE) else "warning"
