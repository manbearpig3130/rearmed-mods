"""RSMods.ini as lines, so that saving a value keeps the file's comments, order and keys this app doesn't know.

Sections and keys match without regard to case and the last occurrence wins, as in the mods' reader
(src/rsmods_ini.c). The Mac app's IniDocument.swift, line for line in what it does.
"""


def _parse(line):
    """("section", name), ("entry", key, value) or ("other",)."""
    s = line.strip(" \t")
    if not s or s.startswith(";") or s.startswith("#"):
        return ("other",)
    if s.startswith("["):
        return ("section", s[1:].split("]", 1)[0].strip(" \t"))
    if "=" not in s:
        return ("other",)
    key, _, value = s.partition("=")
    return ("entry", key.strip(" \t"), value.strip(" \t"))


def _same(a, b):
    return a.lower() == b.lower()


def _one_line(s):
    """A key or a value is one line: a line break pasted into a field would start a line of its own in the file,
    which the mods would read as another key or section."""
    return " ".join(s.replace("\r\n", "\n").replace("\r", "\n").split("\n"))


class IniDocument:
    def __init__(self, text=""):
        self.lines = text.replace("\r\n", "\n").split("\n") if text else []

    @property
    def text(self):
        return "\n".join(self.lines)

    def value(self, section, key):
        current, found = "", None
        for line in self.lines:
            p = _parse(line)
            if p[0] == "section":
                current = p[1]
            elif p[0] == "entry" and _same(current, section) and _same(p[1], key):
                found = p[2]
        return found

    def set(self, section, key, value):
        value = _one_line(value)
        current, header, last_in_section, matched = "", None, None, False
        for i, line in enumerate(self.lines):
            p = _parse(line)
            if p[0] == "section":
                current = p[1]
                if _same(current, section):
                    header = last_in_section = i
            elif p[0] == "entry" and _same(current, section):
                last_in_section = i
                if _same(p[1], key):
                    self.lines[i] = "%s = %s" % (p[1], value)
                    matched = True
            elif p[0] == "other" and _same(current, section) and line.strip(" \t"):
                last_in_section = i  # a comment in the section
        if matched:
            return
        if header is not None and last_in_section is not None:
            self.lines.insert(last_in_section + 1, "%s = %s" % (key, value))
            return
        # a new section at the end, before the file's final newline
        if self.lines and self.lines[-1] == "":
            self.lines.pop()
        if self.lines and self.lines[-1].strip(" \t"):
            self.lines.append("")
        self.lines += ["[%s]" % section, "%s = %s" % (key, value), ""]

    def entries(self, section):
        """Every line of a section, in the file's order: a section that is a list, such as [Custom Tunings]."""
        current, out = "", []
        for line in self.lines:
            p = _parse(line)
            if p[0] == "section":
                current = p[1]
            elif p[0] == "entry" and _same(current, section):
                out.append((p[1], p[2]))
        return out

    def set_entries(self, section, entries):
        """The section's lines become these, where its first line was (its comments stay); a new section goes at
        the end."""
        new = ["%s = %s" % (_one_line(k), _one_line(v)) for k, v in entries]
        current, header, first, out = "", None, None, []
        for line in self.lines:
            p = _parse(line)
            if p[0] == "section":
                current = p[1]
                if header is None and _same(current, section):
                    header = len(out)
                out.append(line)
            elif p[0] == "entry" and _same(current, section):
                if first is None:
                    first = len(out)
            else:
                out.append(line)
        if first is not None:
            out[first:first] = new
        elif header is not None:
            at = header + 1
            while at < len(out) and _parse(out[at])[0] == "other" and out[at].strip(" \t"):
                at += 1  # its comments first
            out[at:at] = new
        else:
            if out and out[-1] == "":
                out.pop()
            if out and out[-1].strip(" \t"):
                out.append("")
            out += ["[%s]" % section] + new + [""]
        self.lines = out
