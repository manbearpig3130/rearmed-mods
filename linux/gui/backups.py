"""RSMods' Backup Profile, the app's half: when the app opens, each save folder (Steam Cloud's
<account>/221680/remote: the profiles and LocalProfiles.json) that changed since its last backup is copied to
Profile_AutoBackups/<account>/Before GUI/<UTC time> in the game folder, and the newest NumberOfBackups are kept.
The library backs up while the game runs, in the same folder (src/mod_profile_backups.c). RS Re-ARMed keeps the
save folders in its steam folder, next to its game folder. The Mac app's ProfileBackups.swift.
"""
import datetime
import os
import shutil

ROOT_NAME = "Profile_AutoBackups"
TIER_NAME = "Before GUI"
NAME_FORMAT = "%Y-%m-%d_%H-%M-%S"


def save_folders(steam_folder):
    """[(account, folder)] of the save folders under a steam folder."""
    try:
        accounts = sorted(os.listdir(steam_folder))
    except OSError:
        return []
    out = []
    for account in accounts:
        folder = os.path.join(steam_folder, account, "221680", "remote")
        if account.isdigit() and os.path.isfile(os.path.join(folder, "LocalProfiles.json")):
            out.append((account, folder))
    return out


def state(folder):
    """A folder's files: name -> size and modified time (to the millisecond)."""
    out = {}
    try:
        names = os.listdir(folder)
    except OSError:
        return out
    for name in names:
        try:
            st = os.stat(os.path.join(folder, name))
        except OSError:
            continue
        if os.path.isfile(os.path.join(folder, name)):
            out[name] = "%d %d" % (st.st_size, int(st.st_mtime * 1000))
    return out


def _is_backup_name(name):
    try:
        return datetime.datetime.strptime(name, NAME_FORMAT).strftime(NAME_FORMAT) == name
    except ValueError:
        return False


def backups(tier):
    """A tier's backups, oldest first (folders named by their UTC time)."""
    try:
        names = os.listdir(tier)
    except OSError:
        return []
    return [os.path.join(tier, n) for n in sorted(n for n in names if _is_backup_name(n))]


def back_up(game_folder, keep, now=None):
    """Backs up every save folder of the install whose game folder this is; the backups made."""
    now = now or datetime.datetime.now(datetime.timezone.utc)
    steam = os.path.join(os.path.dirname(os.path.abspath(game_folder)), "steam")
    made = []
    for account, folder in save_folders(steam):
        tier = os.path.join(game_folder, ROOT_NAME, account, TIER_NAME)
        current = state(folder)
        if not current:
            continue
        have = backups(tier)
        if have and state(have[-1]) == current:
            continue
        target = os.path.join(tier, now.strftime(NAME_FORMAT))
        partial = os.path.join(tier, ".partial_" + os.path.basename(target))
        try:
            shutil.rmtree(partial, ignore_errors=True)
            os.makedirs(tier, exist_ok=True)
            shutil.copytree(folder, partial)  # keeps the files' times
            if state(folder) != current or state(partial) != current or os.path.exists(target):
                shutil.rmtree(partial, ignore_errors=True)
                continue
            os.rename(partial, target)
            made.append(target)
        except OSError:
            shutil.rmtree(partial, ignore_errors=True)
            continue
        for old in backups(tier)[:-max(keep, 1)]:
            shutil.rmtree(old, ignore_errors=True)
    return made
