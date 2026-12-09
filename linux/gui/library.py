"""Installs the mods library the app carries (rearmed-mods.so, built by linux/build.sh) into RS Re-ARMed's mods
folder, <home>/mods, where RS Re-ARMed loads it at startup. The Mac app's ModsLibrary.swift, for one edition.

With it goes Song Stems' helper, rs-stems (stems/), when the app carries it (its stems/: the helper, ONNX Runtime's
library and notices, the model, Demucs' licence): into <home>/stems. Nothing in it is compiled when it is first loaded, as the
Mac's model is for the Neural Engine, so nothing is warmed. A helper or model other than the app's is an update, as the
library is.
"""
import filecmp
import os
import re
import shutil
import subprocess

FILE_NAME = "rearmed-mods.so"
STEMS = "stems"
GPU = "gpu"  # in STEMS: the helper's GPU package, which the app doesn't carry
VERSION_MARKER = b"rearmed-mods-version:"
HERE = os.path.dirname(os.path.abspath(__file__))

# The states, as the Mac app's: (name, version or None)
NO_REARMED, NOT_INSTALLED, INSTALLED, UPDATE_AVAILABLE, NEWER_INSTALLED, NO_BUNDLED = (
    "noRearmed", "notInstalled", "installed", "updateAvailable", "newerInstalled", "noBundledLibrary")


def carried():
    """The library this app carries: beside the app (a packaged copy), or the build of the sources it is in."""
    for path in (os.path.join(HERE, FILE_NAME), os.path.join(HERE, "..", "..", "build", "linux", FILE_NAME)):
        if os.path.isfile(path):
            return os.path.abspath(path)
    return None


def carried_stems():
    """Song Stems' helper this app carries (beside it in a packaged copy), or None."""
    path = os.path.join(HERE, STEMS)
    return path if os.path.isfile(os.path.join(path, "rs-stems")) else None


_CARRIED = object()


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


def game_running():
    try:
        return subprocess.run(["pgrep", "-x", "rs-rearmed"], stdout=subprocess.DEVNULL).returncode == 0
    except OSError:
        return False


class ModsLibrary:
    def __init__(self, bundled=None, game_is_running=game_running, bundled_stems=_CARRIED):
        self.bundled = bundled if bundled is not None else carried()
        self.bundled_stems = carried_stems() if bundled_stems is _CARRIED else bundled_stems
        self.game_is_running = game_is_running
        self.state = (NOT_INSTALLED, None)
        self.message = None
        self.home = os.path.expanduser("~")

    @property
    def bundled_version(self):
        return version_of(self.bundled) if self.bundled else None

    def installed_path(self):
        return os.path.join(self.home, "mods", FILE_NAME)

    def _set_home(self, game_folder):
        self.home = os.path.dirname(os.path.abspath(game_folder))

    def stems_folder(self):
        return os.path.join(self.home, STEMS)

    def stems_current(self):
        """Every file of the app's helper is installed as it is."""
        if not self.bundled_stems:
            return True
        try:
            names = os.listdir(self.bundled_stems)
        except OSError:
            return True
        target = self.stems_folder()
        return all(os.path.isfile(os.path.join(target, n)) and
                   filecmp.cmp(os.path.join(self.bundled_stems, n), os.path.join(target, n), shallow=False)
                   for n in names)

    def _install_stems(self):
        """The app's helper in place of the installed one, whole: copied beside it, then renamed into its place. What
        the installed one has that the app doesn't carry, its GPU package (gpu/: ONNX Runtime's and NVIDIA's libraries,
        set up on the computer, stems/README.md), goes on into the new one."""
        if not self.bundled_stems:
            return
        target = self.stems_folder()
        temp, old = target + ".new", target + ".old"
        shutil.rmtree(temp, ignore_errors=True)
        shutil.rmtree(old, ignore_errors=True)
        shutil.copytree(self.bundled_stems, temp)
        if os.path.isdir(os.path.join(target, GPU)) and not os.path.exists(os.path.join(temp, GPU)):
            os.rename(os.path.join(target, GPU), os.path.join(temp, GPU))
        if os.path.exists(target):
            os.rename(target, old)
        os.rename(temp, target)
        shutil.rmtree(old, ignore_errors=True)

    def refresh(self, game_folder):
        self.message = None
        self._set_home(game_folder)
        if not os.path.isdir(os.path.join(self.home, "game")):
            self.state = (NO_REARMED, None)
            return
        version = self.bundled_version
        if not self.bundled or not version:
            self.state = (NO_BUNDLED, None)
            return
        installed = self.installed_path()
        if not os.path.isfile(installed):
            self.state = (NOT_INSTALLED, None)
        elif filecmp.cmp(installed, self.bundled, shallow=False):
            self.state = (INSTALLED, version) if self.stems_current() else (UPDATE_AVAILABLE, version)
        else:
            have = version_of(installed) or "unknown"
            # never offered as an update: it would put the older library over the newer
            self.state = (NEWER_INSTALLED, have) if is_newer(have, version) else (UPDATE_AVAILABLE, have)

    def install(self, game_folder):
        self._set_home(game_folder)
        if not self.bundled:
            return
        if self.game_is_running():
            self.message = "Quit RS Re-ARMed first."
            return
        target = self.installed_path()
        try:
            os.makedirs(os.path.dirname(target), exist_ok=True)
            # a new file renamed over the old one, never a loaded library overwritten in place
            shutil.copyfile(self.bundled, target + ".new")
            os.chmod(target + ".new", 0o755)
            os.replace(target + ".new", target)
            self._install_stems()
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
            if os.path.exists(self.installed_path()):
                os.remove(self.installed_path())
            if os.path.isfile(os.path.join(self.stems_folder(), "rs-stems")):
                shutil.rmtree(self.stems_folder())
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
                NOT_INSTALLED: "Install them into RS Re-ARMed's mods folder. The settings below work either way.",
                INSTALLED: "RS Re-ARMed loads them at startup. Settings take effect while the game runs.",
                NEWER_INSTALLED: "That's newer than this app's %s, so the app leaves it in place." % (self.bundled_version or ""),
                UPDATE_AVAILABLE: "Installed: %s. Update to this app's version." % v,
                NO_BUNDLED: "Build the library with linux/build.sh, then open this app again."}[name]

    def kind(self):
        """"good", "action" or "warning": the bar's icon and colour."""
        name = self.state[0]
        return "good" if name in (INSTALLED, NEWER_INSTALLED) else "action" if name in (NOT_INSTALLED, UPDATE_AVAILABLE) else "warning"
