"""Key names in RSMods.ini: letters and digits as themselves, other keys as Windows VK_ names (what the Windows GUI
writes), and the key codes the mods map them to (KEYS in src/rsmods_ini.c: the Mac game's own, which RS Re-ARMed's
Linux shell gives the game for the key in the same place on the keyboard).

The Mac app's KeyNames.swift, with one table more: the key a Linux desktop reports (its place on the keyboard, the
kernel's code for it) as the name to write.
"""

# (name, the Mac game's key code). A pressed key is written with the first name of its code.
TABLE = (
    ("A", 0x00), ("S", 0x01), ("D", 0x02), ("F", 0x03), ("H", 0x04), ("G", 0x05), ("Z", 0x06), ("X", 0x07),
    ("C", 0x08), ("V", 0x09), ("B", 0x0b), ("Q", 0x0c), ("W", 0x0d), ("E", 0x0e), ("R", 0x0f), ("Y", 0x10),
    ("T", 0x11), ("1", 0x12), ("2", 0x13), ("3", 0x14), ("4", 0x15), ("6", 0x16), ("5", 0x17), ("9", 0x19),
    ("7", 0x1a), ("8", 0x1c), ("0", 0x1d), ("O", 0x1f), ("U", 0x20), ("I", 0x22), ("P", 0x23), ("L", 0x25),
    ("J", 0x26), ("K", 0x28), ("N", 0x2d), ("M", 0x2e),
    ("OEM_PLUS", 0x18), ("OEM_MINUS", 0x1b), ("OEM_6", 0x1e), ("OEM_4", 0x21), ("OEM_7", 0x27),
    ("OEM_1", 0x29), ("OEM_5", 0x2a), ("OEM_COMMA", 0x2b), ("OEM_2", 0x2c), ("OEM_PERIOD", 0x2f),
    ("OEM_3", 0x32),
    ("RETURN", 0x24), ("TAB", 0x30), ("SPACE", 0x31), ("BACK", 0x33),
    ("F1", 0x7a), ("F2", 0x78), ("F3", 0x63), ("F4", 0x76), ("F5", 0x60), ("F6", 0x61), ("F7", 0x62),
    ("F8", 0x64), ("F9", 0x65), ("F10", 0x6d), ("F11", 0x67), ("F12", 0x6f), ("F13", 0x69), ("F14", 0x6b),
    ("F15", 0x71), ("F16", 0x6a), ("F17", 0x40), ("F18", 0x4f), ("F19", 0x50), ("F20", 0x5a),
    ("INSERT", 0x72), ("HOME", 0x73), ("PRIOR", 0x74), ("DELETE", 0x75), ("END", 0x77),
    ("NEXT", 0x79), ("LEFT", 0x7b), ("RIGHT", 0x7c), ("DOWN", 0x7d), ("UP", 0x7e),
    ("DECIMAL", 0x41), ("MULTIPLY", 0x43), ("ADD", 0x45), ("NUMLOCK", 0x47),
    ("DIVIDE", 0x4b), ("SUBTRACT", 0x4e),
    ("NUMPAD0", 0x52), ("NUMPAD1", 0x53), ("NUMPAD2", 0x54), ("NUMPAD3", 0x55), ("NUMPAD4", 0x56),
    ("NUMPAD5", 0x57), ("NUMPAD6", 0x58), ("NUMPAD7", 0x59), ("NUMPAD8", 0x5b), ("NUMPAD9", 0x5c),
    # other names the mods read
    ("ESCAPE", 0x35), ("HELP", 0x72), ("CLEAR", 0x47),
)
CODE = {}
for _name, _code in TABLE:
    CODE.setdefault(_name, _code)

# How a key shows in the app, where its name is not what is on it (a PC keyboard's words, where the Mac app has a
# Mac keyboard's)
FRIENDLY = {
    "OEM_PLUS": "=", "OEM_MINUS": "-", "OEM_6": "]", "OEM_4": "[", "OEM_7": "'", "OEM_1": ";",
    "OEM_5": "\\", "OEM_COMMA": ",", "OEM_2": "/", "OEM_PERIOD": ".", "OEM_3": "`",
    "RETURN": "Enter", "TAB": "Tab", "SPACE": "Space", "BACK": "Backspace", "DELETE": "Delete",
    "INSERT": "Insert", "HOME": "Home", "END": "End", "PRIOR": "Page Up", "NEXT": "Page Down",
    "LEFT": "←", "RIGHT": "→", "UP": "↑", "DOWN": "↓",
    "DECIMAL": "Keypad .", "MULTIPLY": "Keypad *", "ADD": "Keypad +", "NUMLOCK": "Num Lock",
    "DIVIDE": "Keypad /", "SUBTRACT": "Keypad -", "ESCAPE": "Esc", "HELP": "Insert", "CLEAR": "Num Lock",
}

# The kernel's code of a key (its place on the keyboard; a desktop's hardware key code less 8) to the name of the
# key in that place
EVDEV = {
    1: "ESCAPE", 2: "1", 3: "2", 4: "3", 5: "4", 6: "5", 7: "6", 8: "7", 9: "8", 10: "9", 11: "0",
    12: "OEM_MINUS", 13: "OEM_PLUS", 14: "BACK", 15: "TAB",
    16: "Q", 17: "W", 18: "E", 19: "R", 20: "T", 21: "Y", 22: "U", 23: "I", 24: "O", 25: "P",
    26: "OEM_4", 27: "OEM_6", 28: "RETURN",
    30: "A", 31: "S", 32: "D", 33: "F", 34: "G", 35: "H", 36: "J", 37: "K", 38: "L",
    39: "OEM_1", 40: "OEM_7", 41: "OEM_3", 43: "OEM_5",
    44: "Z", 45: "X", 46: "C", 47: "V", 48: "B", 49: "N", 50: "M", 51: "OEM_COMMA", 52: "OEM_PERIOD", 53: "OEM_2",
    55: "MULTIPLY", 57: "SPACE",
    59: "F1", 60: "F2", 61: "F3", 62: "F4", 63: "F5", 64: "F6", 65: "F7", 66: "F8", 67: "F9", 68: "F10",
    69: "NUMLOCK", 71: "NUMPAD7", 72: "NUMPAD8", 73: "NUMPAD9", 74: "SUBTRACT", 75: "NUMPAD4", 76: "NUMPAD5",
    77: "NUMPAD6", 78: "ADD", 79: "NUMPAD1", 80: "NUMPAD2", 81: "NUMPAD3", 82: "NUMPAD0", 83: "DECIMAL",
    87: "F11", 88: "F12", 98: "DIVIDE", 102: "HOME", 103: "UP", 104: "PRIOR", 105: "LEFT", 106: "RIGHT",
    107: "END", 108: "DOWN", 109: "NEXT", 110: "INSERT", 111: "DELETE",
    183: "F13", 184: "F14", 185: "F15", 186: "F16", 187: "F17", 188: "F18", 189: "F19", 190: "F20",
}
EVDEV_ESCAPE, EVDEV_BACKSPACE = 1, 14


def _bare(value):
    v = value.upper()
    return v[3:] if v.startswith("VK_") else v


def ini_value(name):
    """The value to write for a key's name."""
    return name if len(name) == 1 else "VK_" + name


def ini_value_for_evdev(code):
    """The value to write for a pressed key, or None if the mods can't use it."""
    name = EVDEV.get(code)
    return ini_value(name) if name in CODE else None


def code(value):
    """The game's key code for a value of the file, or None."""
    return CODE.get(_bare(value))


def display(value):
    """How a key shows in the app: "R", "F5", "Page Up", "Keypad 3"."""
    name = _bare(value)
    if not name:
        return ""
    if name in FRIENDLY:
        return FRIENDLY[name]
    if name.startswith("NUMPAD"):
        return "Keypad " + name[6:]
    return name


def is_known(value):
    return not value or code(value) is not None
