#!/usr/bin/env python3
"""Re-ARMed Mods for Linux: the installer and settings app of rearmed-mods, as the Mac's (gui/).

A sidebar of the mods by what they change, and the keybindings. Each mod is a row with its switch; its settings and
keys open under it while it is on. It edits RSMods.ini in the game folder (~/.local/share/rs-rearmed/game, or another
chosen with Change...): every change is saved at once and the mods pick it up while the game runs. The file's comments
and the keys the app doesn't know are kept; editing the file elsewhere reloads it here.

    python3 linux/gui/app.py [--game-folder DIR]

The window is GTK 3 (PyGObject), which a Linux desktop has; what it shows and writes is in the modules beside it,
which need no window: catalog.py (the Mac app's lists), store.py, ini.py, keys.py, library.py, backups.py.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import gi  # noqa: E402

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gdk, Gio, GLib, Gtk, Pango  # noqa: E402

import captions  # noqa: E402
import catalog  # noqa: E402
import gpu as gpu_module  # noqa: E402
import keys  # noqa: E402
import library as library_module  # noqa: E402
from store import SettingsStore  # noqa: E402

TITLE = "Re-ARMed Mods"
CSS = b"""
.library-bar.good { background-color: alpha(#34c759, 0.14); }
.library-bar.action { background-color: alpha(@theme_selected_bg_color, 0.14); }
.library-bar.warning, .problem-bar { background-color: alpha(#ff9500, 0.16); }
.good-icon { color: #2fa84f; }
.warning-icon { color: #e08600; }
.action-icon { color: @theme_selected_bg_color; }
.page-title { font-size: 1.35em; font-weight: 600; }
.mods-box { background-color: @theme_base_color; border: 1px solid @borders; border-radius: 8px; }
.mod-settings { background-color: alpha(@theme_fg_color, 0.04); }
.mod-label { font-weight: 600; }
.strong { font-weight: 600; }
.dim { opacity: 0.66; }
.caption { font-size: 0.86em; opacity: 0.66; }
.note { color: #e08600; font-size: 0.86em; }
.badge { background-color: alpha(@theme_fg_color, 0.13); border-radius: 9px; padding: 0 7px; font-size: 0.86em; }
.sidebar-header { font-size: 0.86em; font-weight: 600; opacity: 0.6; }
.key-button.recording label { color: @theme_selected_bg_color; }
.key-button.conflict label { color: #e08600; }
.mono { font-family: monospace; }
"""
# The Mac's symbols for the pages, as a desktop's icon names
ICONS = {"tv": "video-display-symbolic", "guitars": "audio-x-generic-symbolic",
         "paintpalette": "applications-graphics-symbolic", "repeat": "media-playlist-repeat-symbolic",
         "speaker.wave.2": "audio-volume-high-symbolic", "music.note.list": "folder-music-symbolic",
         "person.crop.circle": "avatar-default-symbolic", "keyboard": "input-keyboard-symbolic"}
KEYBINDINGS = "Keybindings"


def label(text, *classes, wrap=False, xalign=0.0, selectable=False):
    w = Gtk.Label(label=text, xalign=xalign)
    for c in classes:
        w.get_style_context().add_class(c)
    if wrap:
        w.set_line_wrap(True)
        w.set_max_width_chars(60)
    w.set_selectable(selectable)
    return w


def caption(text):
    return label(text, "caption", wrap=True)


def hbox(*children, spacing=8):
    b = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=spacing)
    for c in children:
        b.pack_start(c, False, False, 0)
    return b


def screens():
    """The desktop's screens as (name, (left, top)): each one's top left corner from the main screen's, as RSMods'
    SecondaryMonitorX/YPosition have it (the Mac app's Screens.topLeft). GDK's main screen, or its first."""
    display = Gdk.Display.get_default()
    if display is None:
        return []
    monitors = [display.get_monitor(i) for i in range(display.get_n_monitors())]
    main = display.get_primary_monitor() or (monitors[0] if monitors else None)
    if main is None:
        return []
    m = main.get_geometry()
    out = []
    for i, mon in enumerate(monitors):
        g = mon.get_geometry()
        name = " ".join(x for x in (mon.get_manufacturer(), mon.get_model()) if x) or "Screen %d" % (i + 1)
        out.append(("%s (%d x %d)" % (name, g.width, g.height), (g.x - m.x, g.y - m.y)))
    return out


def input_names(cards="/proc/asound/cards"):
    """The names the game gives this computer's inputs, as far as they can be told without it: each sound card that
    records, by the name its driver gives (RS Re-ARMed's Linux build names an input after its card, and an interface's
    channels "<card> channel 1" and on, which the card's name is part of)."""
    names = []
    try:
        with open(cards, encoding="utf-8", errors="replace") as f:
            lines = f.read().splitlines()
    except OSError:
        return names
    for line in lines:
        head = line.split("]:", 1)
        if len(head) != 2 or not head[0].strip().split("[")[0].strip().isdigit():
            continue
        number = head[0].strip().split("[")[0].strip()
        name = head[1].split(" - ", 1)[-1].strip()
        folder = os.path.join(os.path.dirname(cards), "card" + number)
        try:
            records = any(e.startswith("pcm") and e.endswith("c") for e in os.listdir(folder))
        except OSError:
            records = True  # (no folder to look in: listed all the same)
        if name and records and name not in names:
            names.append(name)
    return names


def spacer():
    b = Gtk.Box()
    b.set_hexpand(True)
    return b


class App(Gtk.Window):
    def __init__(self, store, library):
        super().__init__(title=TITLE)
        self.store, self.library = store, library
        self.page = catalog.CATEGORIES[0][0]
        self.recording = None      # the key button waiting for a key
        self.key_buttons = []      # (button, section, key) of the page shown
        self.rows = {}             # mod key -> (the box under its switch, its switch)
        self.badges = {}           # page name -> its count's label
        self.loading = False       # widgets are being filled: their handlers write nothing
        self.nvidia = None         # the NVIDIA GPU's name ("" for none), once Song Stems' settings have asked
        self.gpus = []             # and the GPUs' makers, then
        self.gpu_run = None        # gpu.sh, run from Song Stems' settings: while it runs, and what it said after
        self.gpu_view = None       # where Song Stems' settings show what it says
        self.gpu_pending = False   # a showing of it is on its way
        self.set_default_size(920, 660)
        self.set_size_request(860, 600)
        provider = Gtk.CssProvider()
        provider.load_from_data(CSS)
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)

        root = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        self.add(root)
        self.library_bar = Gtk.Box()
        root.pack_start(self.library_bar, False, False, 0)
        self.problem_bar = Gtk.Box()
        root.pack_start(self.problem_bar, False, False, 0)
        root.pack_start(Gtk.Separator(), False, False, 0)
        self.middle = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL)
        root.pack_start(self.middle, True, True, 0)
        self.middle.pack_start(self.make_sidebar(), False, False, 0)
        self.middle.pack_start(Gtk.Separator(orientation=Gtk.Orientation.VERTICAL), False, False, 0)
        content = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        self.middle.pack_start(content, True, True, 0)
        head = Gtk.Box(spacing=8)
        head.set_border_width(12)
        head.set_margin_start(4), head.set_margin_end(4)
        self.title_label = label("", "page-title")
        self.title_label.set_ellipsize(Pango.EllipsizeMode.END)
        head.pack_start(self.title_label, True, True, 0)
        self.search = Gtk.SearchEntry(placeholder_text="Search Mods")
        self.search.set_size_request(200, -1)
        self.search.connect("changed", lambda *_: self.show_page())  # (at once: "search-changed" waits a moment)
        head.pack_end(self.search, False, False, 0)
        content.pack_start(head, False, False, 0)
        self.scroller = Gtk.ScrolledWindow()
        self.scroller.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        # A classic scrollbar, not GTK 3's overlay one: each page is new content in the scroller, and after a switch
        # the overlay bar couldn't be grabbed (the new page's viewport over it), on X11 and under KDE alike
        self.scroller.set_overlay_scrolling(False)
        content.pack_start(self.scroller, True, True, 0)
        root.pack_start(Gtk.Separator(), False, False, 0)
        root.pack_start(self.make_footer(), False, False, 0)

        self.connect("key-press-event", self.on_key)
        self.connect("notify::is-active", lambda *_: self.is_active() and self.refresh_library())
        self.connect("destroy", lambda *_: self.gpu_run and self.gpu_run.stop())  # (a download doesn't outlive the app)
        self.connect("destroy", Gtk.main_quit)
        GLib.timeout_add_seconds(1, self.tick)
        self.refresh_library()
        self.show_page()
        # Backup Profile: when the app opens, as RSMods' app does
        self.store.back_up_profiles(done=lambda status: GLib.idle_add(self.set_status, status))

    # --- the bars ----------------------------------------------------------------------------------------------
    def refresh_library(self):
        self.library.refresh(self.store.game_folder)
        self.draw_library_bar()

    def draw_library_bar(self):
        lib, bar = self.library, self.library_bar
        for c in bar.get_children():
            bar.remove(c)
        ctx = bar.get_style_context()
        for c in ("good", "action", "warning"):
            ctx.remove_class(c)
        ctx.add_class("library-bar"), ctx.add_class(lib.kind())
        bar.set_spacing(10), bar.set_border_width(10)
        icon = Gtk.Image.new_from_icon_name({"good": "emblem-ok-symbolic", "action": "go-down-symbolic",
                                             "warning": "dialog-warning-symbolic"}[lib.kind()], Gtk.IconSize.LARGE_TOOLBAR)
        icon.get_style_context().add_class(lib.kind() + "-icon")
        bar.pack_start(icon, False, False, 0)
        text = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        text.pack_start(label(lib.title(), "strong"), False, False, 0)
        text.pack_start(label(lib.message or lib.detail(), "dim", wrap=True), False, False, 0)
        bar.pack_start(text, True, True, 0)
        state = lib.state[0]

        def button(title, action, suggested=False):
            b = Gtk.Button(label=title)
            b.set_valign(Gtk.Align.CENTER)
            if suggested:
                b.get_style_context().add_class("suggested-action")
            b.connect("clicked", lambda *_: (action(self.store.game_folder), self.draw_library_bar()))
            bar.pack_end(b, False, False, 0)
        if state == library_module.NOT_INSTALLED:
            button("Install Mods", lib.install, True)
        elif state == library_module.UPDATE_AVAILABLE:
            button("Remove", lib.uninstall)
            button("Update Mods", lib.install, True)
        elif state in (library_module.INSTALLED, library_module.NEWER_INSTALLED):
            button("Remove Mods", lib.uninstall)
        elif state == library_module.NO_REARMED:
            link = Gtk.LinkButton.new_with_label("https://github.com/bbelgg/rs-rearmed", "Get RS Re-ARMed")
            link.set_valign(Gtk.Align.CENTER)
            bar.pack_end(link, False, False, 0)
        bar.show_all()

    def draw_problem_bar(self):
        bar = self.problem_bar
        for c in bar.get_children():
            bar.remove(c)
        bar.get_style_context().add_class("problem-bar")
        if self.store.problem:
            bar.set_spacing(8), bar.set_border_width(10)
            icon = Gtk.Image.new_from_icon_name("dialog-warning-symbolic", Gtk.IconSize.BUTTON)
            icon.get_style_context().add_class("warning-icon")
            bar.pack_start(icon, False, False, 0)
            bar.pack_start(label(self.store.problem, wrap=True), True, True, 0)
            b = Gtk.Button(label="Choose Game Folder…")
            b.connect("clicked", lambda *_: self.choose_game_folder())
            bar.pack_end(b, False, False, 0)
            bar.show_all()
        else:
            bar.set_border_width(0)
        self.middle.set_sensitive(self.store.folder_exists)

    def make_footer(self):
        foot = Gtk.Box(spacing=10)
        foot.set_border_width(8)
        foot.set_margin_start(4), foot.set_margin_end(4)
        foot.pack_start(Gtk.Image.new_from_icon_name("folder-symbolic", Gtk.IconSize.MENU), False, False, 0)
        self.folder_label = label("", "dim")
        self.folder_label.set_ellipsize(Pango.EllipsizeMode.MIDDLE)
        foot.pack_start(self.folder_label, False, False, 0)
        change = Gtk.Button(label="Change…")
        change.connect("clicked", lambda *_: self.choose_game_folder())
        foot.pack_start(change, False, False, 0)
        self.show_ini = Gtk.Button(label="Show RSMods.ini")
        self.show_ini.connect("clicked", lambda *_: self.open_folder(self.store.game_folder))
        foot.pack_start(self.show_ini, False, False, 0)
        self.status_label = label("", "dim", xalign=1.0)
        self.status_label.set_ellipsize(Pango.EllipsizeMode.END)
        foot.pack_end(self.status_label, True, True, 0)
        return foot

    def set_status(self, text=None):
        if text is not None:
            self.store.status = text
        self.status_label.set_text(self.store.status)
        home = os.path.expanduser("~")
        path = self.store.game_folder
        self.folder_label.set_text("~" + path[len(home):] if path.startswith(home + os.sep) else path)
        self.show_ini.set_sensitive(self.store.folder_exists)
        self.draw_problem_bar()
        return False

    def choose_game_folder(self):
        dialog = Gtk.FileChooserNative.new("Choose the RS Re-ARMed game folder (the one with RSMods.ini)", self,
                                           Gtk.FileChooserAction.SELECT_FOLDER, "Choose", None)
        dialog.set_current_folder(self.store.game_folder if self.store.folder_exists else os.path.expanduser("~"))
        if dialog.run() == Gtk.ResponseType.ACCEPT and dialog.get_filename():
            self.store.use(dialog.get_filename())
            self.refresh_library()
            self.show_page()
        dialog.destroy()

    def open_folder(self, folder):
        try:
            Gio.AppInfo.launch_default_for_uri(GLib.filename_to_uri(folder, None), None)
        except GLib.Error as e:
            self.set_status("Couldn't open %s: %s" % (folder, e.message))

    # --- the sidebar -------------------------------------------------------------------------------------------
    def make_sidebar(self):
        self.sidebar = Gtk.ListBox()
        self.sidebar.set_size_request(200, -1)
        self.sidebar.get_style_context().add_class("sidebar")

        def header(text):
            row = Gtk.ListBoxRow(selectable=False, activatable=False)
            lab = label(text, "sidebar-header")
            lab.set_margin_start(10), lab.set_margin_top(10), lab.set_margin_bottom(2)
            row.add(lab)
            self.sidebar.add(row)

        def page(name, icon):
            row = Gtk.ListBoxRow()
            box = Gtk.Box(spacing=8)
            box.set_border_width(6)
            box.set_margin_start(6), box.set_margin_end(4)
            if icon in ICONS:
                box.pack_start(Gtk.Image.new_from_icon_name(ICONS[icon], Gtk.IconSize.MENU), False, False, 0)
            else:
                box.pack_start(label("⑦", xalign=0.5), False, False, 0)  # the Mac's 7 in a circle
            box.pack_start(label(name), True, True, 0)
            badge = label("", "badge", xalign=0.5)
            badge.set_no_show_all(True)
            box.pack_end(badge, False, False, 0)
            self.badges[name] = badge
            row.add(box)
            row.page = name
            self.sidebar.add(row)
        header("Mods")
        for name, icon, _, _ in catalog.CATEGORIES:
            page(name, icon)
        header("Keys")
        page(KEYBINDINGS, "keyboard")
        for row in self.sidebar.get_children():
            if getattr(row, "page", None) == self.page:
                self.sidebar.select_row(row)
        self.sidebar.connect("row-selected", self.on_page_chosen)
        return self.sidebar

    def on_page_chosen(self, _, row):
        if row is None or getattr(row, "page", None) is None or self.loading:
            return
        self.page = row.page
        if self.search.get_text():
            self.search.set_text("")  # choosing a page ends a search (which shows the page)
        else:
            self.show_page()

    def draw_badges(self):
        for name, _, mod_keys, _ in catalog.CATEGORIES:
            n = sum(1 for k in mod_keys if self.store.is_on(k))  # the mods that are on
            self.badges[name].set_text(str(n))
            self.badges[name].set_visible(n > 0)

    # --- a page ------------------------------------------------------------------------------------------------
    def show_page(self):
        self.stop_recording()
        at = self.scroller.get_vadjustment().get_value() if self.scroller.get_child() else 0
        if self.scroller.get_child():
            self.scroller.remove(self.scroller.get_child())
        self.key_buttons, self.rows = [], {}
        query = self.search.get_text().strip()
        self.loading = True
        if query:
            self.title_label.set_text("Mods with “%s”" % query)
            q = query.lower()
            found = [m for m in catalog.MODS if q in m[0].lower() or q in catalog.linux_help(m).lower()]
            page = self.mods_page(found, ("" if found else "No mod matches. ") + "Not on Linux yet: "
                                  + ", ".join(catalog.NOT_YET) + ".")
        elif self.page == KEYBINDINGS:
            self.title_label.set_text(KEYBINDINGS)
            page = self.keybindings_page()
        else:
            self.title_label.set_text(self.page)
            category = next(c for c in catalog.CATEGORIES if c[0] == self.page)
            page = self.mods_page(catalog.category_mods(self.page), catalog.linux_footnote(category))
        self.loading = False
        self.scroller.add(page)
        self.scroller.show_all()
        GLib.idle_add(lambda: self.scroller.get_vadjustment().set_value(at) and False)
        self.after_change()

    def mods_page(self, mods, footnote=None):
        page = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        page.set_margin_start(16), page.set_margin_end(16), page.set_margin_bottom(16)
        if mods:
            box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
            box.get_style_context().add_class("mods-box")
            for i, m in enumerate(mods):
                if i:
                    box.pack_start(Gtk.Separator(), False, False, 0)
                box.pack_start(self.mod_row(m), False, False, 0)
            page.pack_start(box, False, False, 0)
        if footnote:
            note = caption(footnote)
            note.set_margin_start(4)
            page.pack_start(note, False, False, 0)
        return page

    def mod_row(self, m):
        """A mod: what it does and its switch, and while it is on its settings and keys."""
        name, key = m[0], m[1]
        row = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        top = Gtk.Box(spacing=12)
        top.set_border_width(9)
        top.set_margin_start(3), top.set_margin_end(3)
        text = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        text.pack_start(label(name, "mod-label"), False, False, 0)
        text.pack_start(label(catalog.linux_help(m), "dim", wrap=True), False, False, 0)
        note = catalog.linux_note(m)
        if note:
            text.pack_start(label(note, "note", wrap=True), False, False, 0)
        top.pack_start(text, True, True, 0)
        switch = Gtk.Switch()
        switch.set_valign(Gtk.Align.CENTER)
        switch.set_active(self.store.is_on(key))
        switch.set_tooltip_text(name)
        switch.connect("notify::active", self.on_switch, key)
        top.pack_end(switch, False, False, 0)
        row.pack_start(top, False, False, 0)
        under = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        row.pack_start(under, False, False, 0)
        self.rows[key] = (under, switch)
        self.fill_under(key)
        return row

    def on_switch(self, switch, _, key):
        if self.loading:
            return
        self.store.toggle(key, switch.get_active())
        self.loading = True
        self.fill_under(key)
        self.loading = False
        self.rows[key][0].show_all()
        self.after_change()

    def fill_under(self, key):
        """A mod's settings and keys, under its switch while it is on."""
        under = self.rows[key][0]
        for c in under.get_children():
            under.remove(c)
        self.key_buttons = [k for k in self.key_buttons if k[3] != key]
        binds = catalog.keybinds_of(key)
        build = getattr(self, "settings_" + key, None)
        if not self.store.is_on(key) or key in catalog.NOT_ON_LINUX or not (build or binds):
            return
        sep = Gtk.Separator()
        sep.set_margin_start(12)
        under.pack_start(sep, False, False, 0)
        holder = Gtk.Box()
        holder.get_style_context().add_class("mod-settings")
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        box.set_border_width(12)
        holder.pack_start(box, True, True, 0)
        if build:
            for w in build():
                box.pack_start(w, False, False, 0)
        if binds:
            if build:
                box.pack_start(Gtk.Separator(), False, False, 0)
            for b in binds:
                box.pack_start(hbox(label(b[0] + " key"), spacer(), self.key_button(b, key)), False, False, 0)
        under.pack_start(holder, False, False, 0)

    def rebuild(self, key):
        """A mod's settings made again (a list in them grew or shrank)."""
        self.loading = True
        self.fill_under(key)
        self.loading = False
        self.rows[key][0].show_all()
        self.after_change()

    def after_change(self):
        """What follows from any change: the counts, the keys bound twice, the status."""
        self.draw_badges()
        duplicates = self.store.duplicate_keys()
        for button, section, key, _ in self.key_buttons:
            self.draw_key_button(button, section, key, (section + "/" + key) in duplicates)
        self.set_status()

    def tick(self):
        if self.store.reload_if_changed():
            self.show_page()
        return True

    # --- keys --------------------------------------------------------------------------------------------------
    def key_button(self, bind, mod_key=None):
        """A key binding field: click it and press a key, as in the Windows GUI. Escape cancels, Backspace clears."""
        _, section, key, _ = bind
        b = Gtk.Button()
        b.set_size_request(130, -1)
        b.get_style_context().add_class("key-button")
        b.connect("clicked", lambda *_: self.stop_recording() if self.recording is b else self.start_recording(b))
        b.rejected = False
        self.key_buttons.append((b, section, key, mod_key))
        return b

    def draw_key_button(self, b, section, key, conflict):
        value = self.store.value(section, key)
        known = keys.is_known(value)
        ctx = b.get_style_context()
        for c in ("recording", "conflict"):
            ctx.remove_class(c)
        if self.recording is b:
            ctx.add_class("recording")
            b.set_label("Key not supported" if b.rejected else "Press a key…")
            b.set_tooltip_text("Press the key to bind. Escape cancels, Backspace clears.")
            return
        b.set_label("None" if not value else keys.display(value) if known else value)
        if conflict or not known:
            ctx.add_class("conflict")
        b.set_tooltip_text("The mods don't know the key \"%s\"." % value if not known
                           else "This key is bound to more than one action." if conflict else "Click, then press a key.")

    def start_recording(self, b):
        self.stop_recording()
        self.recording, b.rejected = b, False
        self.after_change()

    def stop_recording(self):
        if self.recording is not None:
            self.recording = None
            self.after_change()

    def on_key(self, _, event):
        b = self.recording
        if b is None:
            return False
        section, key = next((s, k) for w, s, k, _ in self.key_buttons if w is b)
        code = event.hardware_keycode - 8  # the kernel's code for the key's place on the keyboard
        if code == keys.EVDEV_ESCAPE:
            self.stop_recording()
        elif code == keys.EVDEV_BACKSPACE:
            self.recording = None
            self.store.set(section, key, "")
            self.after_change()
        else:
            value = keys.ini_value_for_evdev(code)
            if value:
                self.recording = None
                self.store.set(section, key, value)
            else:
                b.rejected = True
            self.after_change()
        return True

    def keybindings_page(self):
        page = Gtk.Box(spacing=10, homogeneous=True)
        page.set_margin_start(16), page.set_margin_end(16), page.set_margin_bottom(16)

        def column(title, binds, footer=None):
            frame = Gtk.Frame(label=title)
            box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
            box.set_border_width(8)
            for b in binds:
                name = label(b[0])
                name.set_ellipsize(Pango.EllipsizeMode.END)
                if b[3] is not None and not self.store.is_on(b[3]):
                    name.get_style_context().add_class("dim")
                    name.set_tooltip_text("Its mod is off")
                row = Gtk.Box(spacing=4)
                row.pack_start(name, True, True, 0)
                row.pack_end(self.key_button(b), False, False, 0)
                box.pack_start(row, False, False, 0)
            if footer:
                box.pack_start(caption(footer), False, False, 4)
            frame.add(box)
            return frame
        page.pack_start(column("Mod Key Bindings", catalog.MOD_KEYBINDS), True, True, 0)
        page.pack_start(column("Audio Key Bindings", catalog.AUDIO_KEYBINDS, captions.KEYBINDINGS_AUDIO), True, True, 0)
        return page

    # --- the parts a mod's settings are made of ----------------------------------------------------------------
    def changed(self, section, key, value):
        if not self.loading:
            self.store.set(section, key, value)
            self.after_change()

    def when_picker(self, key, options, section=catalog.TOGGLES, get=None, put=None):
        """Radio buttons for one value: (value, label) each."""
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        current = (get() if get else self.store.value(section, key)).lower()
        first = None
        for value, text in options:
            r = Gtk.RadioButton.new_with_label_from_widget(first, text)
            first = first or r
            r.set_active(value == current)
            r.connect("toggled", lambda w, v=value: w.get_active() and not self.loading and
                      ((put(v), self.after_change()) if put else self.changed(section, key, v)))
            box.pack_start(r, False, False, 0)
        if current not in [v for v, _ in options] and first is not None:
            hidden = Gtk.RadioButton.new_from_widget(first)  # a value that is none of them: none is chosen
            hidden.set_active(True)
        return box

    def number_field(self, text, key, lo, hi, step=1.0, unit="", scale=1.0, section=None):
        """A number with a stepper and its unit."""
        spin = Gtk.SpinButton.new_with_range(lo, hi, step)
        spin.set_digits(0 if step >= 1 else 1)
        spin.set_value(self.store.number(key, scale, section))
        spin.set_width_chars(7)
        spin.set_alignment(1.0)

        def put(w):
            if not self.loading:
                self.store.set_number(key, w.get_value(), scale, section)
                self.after_change()
        spin.connect("value-changed", put)
        u = label(unit, "dim")
        u.set_size_request(52 if len(unit) < 9 else -1, -1)
        row = hbox(label(text), spacer(), spin, u)
        row.spin = spin
        return row

    def slider(self, text, lo, hi, step, get, put, shown, label_width=48, value_width=44, mono=False):
        """A slider with its name before it and its value after."""
        name = label(text)
        name.set_size_request(label_width, -1)
        scale = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, lo, hi, step)
        scale.set_draw_value(False)
        scale.set_value(get())
        value = label(shown(get()), "mono" if mono else "dim", xalign=1.0)
        value.set_size_request(value_width, -1)

        def moved(w):
            v = round(w.get_value() / step) * step
            value.set_text(shown(v))
            if not self.loading:
                put(v)
                self.after_change()
        scale.connect("value-changed", moved)
        row = Gtk.Box(spacing=8)
        row.pack_start(name, False, False, 0)
        row.pack_start(scale, True, True, 0)
        row.pack_start(value, False, False, 0)
        row.scale = scale
        return row

    def setting_slider(self, text, key, lo, hi):
        return self.slider(text, lo, hi, 1, lambda: self.store.number(key), lambda v: self.store.set_number(key, v),
                           lambda v: "%d" % v)

    def picker(self, text, section, key, options, width=None):
        """A value chosen from a list: (value, label) each; one the list hasn't got is kept, and shown as it is."""
        combo = Gtk.ComboBoxText()
        current = self.store.value(section, key)
        options = list(options)
        if current not in [v for v, _ in options]:
            options.append((current, current))
        for value, name in options:
            combo.append(value, name)
        combo.set_active_id(current)
        combo.connect("changed", lambda w: w.get_active_id() is not None and self.changed(section, key, w.get_active_id()))
        if width:
            combo.set_size_request(width, -1)
        return hbox(label(text), spacer(), combo) if text else combo

    def check(self, text, on, put):
        c = Gtk.CheckButton()
        lab = label(text, wrap=True)
        c.add(lab)
        c.set_active(on)
        c.connect("toggled", lambda w: not self.loading and (put(w.get_active()), self.after_change()))
        return c

    def toggle_check(self, text, key):
        """A checkbox for an on/off key of [Toggle Switches]."""
        return self.check(text, self.store.is_on(key), lambda on: self.store.toggle(key, on))

    def entry(self, section, key, placeholder="", width=None):
        e = Gtk.Entry(placeholder_text=placeholder)
        e.set_text(self.store.value(section, key))
        e.connect("changed", lambda w: self.changed(section, key, w.get_text()))
        if width:
            e.set_width_chars(width)
        return e

    def color_cell(self, section, key, fallback, shows_game=True, reset_help="Back to the game's color"):
        """A color well, and what clears the key again."""
        box = Gtk.Box(spacing=6)
        well = Gtk.ColorButton()  # (no alpha: a ColorButton has none unless asked)
        hex_label = label("", "mono") if shows_game else None
        reset = Gtk.Button.new_from_icon_name("edit-undo-symbolic", Gtk.IconSize.MENU)
        reset.set_relief(Gtk.ReliefStyle.NONE)
        reset.set_tooltip_text(reset_help)

        def draw():
            value = self.store.color_value(section, key)
            fall = fallback() if callable(fallback) else fallback
            rgba = Gdk.RGBA()
            if not rgba.parse("#" + (value or fall)[:6]):
                rgba.parse("#808080")
            was, self.loading = self.loading, True
            well.set_rgba(rgba)
            self.loading = was
            if hex_label is not None:
                hex_label.set_text(value or "Game's")
            reset.set_sensitive(value is not None)

        def chosen(w):
            if self.loading:
                return
            c = w.get_rgba()
            self.store.set(section, key, "%02X%02X%02X" % tuple(int(round(min(max(x, 0), 1) * 255)) for x in (c.red, c.green, c.blue)))
            draw()
            self.after_change()

        def cleared(_):
            self.store.set(section, key, "")
            draw()
            self.after_change()
        well.connect("color-set", chosen)
        reset.connect("clicked", cleared)
        box.pack_start(well, False, False, 0)
        if hex_label is not None:
            hex_label.set_size_request(64, -1)
            box.pack_start(hex_label, False, False, 0)
        box.pack_start(reset, False, False, 0)
        box.draw = draw
        draw()
        return box

    def grid(self, column_spacing=10, row_spacing=6):
        g = Gtk.Grid()
        g.set_column_spacing(column_spacing), g.set_row_spacing(row_spacing)
        return g

    def string_color_grid(self, prefix):
        """The six strings of PREFIX in [String Colors], for normal and colorblind mode."""
        g = self.grid()
        g.attach(label("Normal", "caption"), 1, 0, 1, 1)
        g.attach(label("Colorblind", "caption"), 2, 0, 1, 1)
        for i, name in enumerate(catalog.STRING_NAMES):
            g.attach(label(name), 0, i + 1, 1, 1)
            g.attach(self.color_cell(catalog.STRING_COLORS, "%s%d_N" % (prefix, i), catalog.DEFAULT_COLORS[i], False), 1, i + 1, 1, 1)
            g.attach(self.color_cell(catalog.STRING_COLORS, "%s%d_CB" % (prefix, i), catalog.DEFAULT_COLORBLIND_COLORS[i], False), 2, i + 1, 1, 1)
        return g

    # --- each mod's settings (the Mac app's ModSettings.swift) -------------------------------------------------
    def settings_ToggleLoft(self):
        return [self.when_picker("ToggleLoftWhen", [("startup", "As soon as the game starts"), ("song", "Only when in a song"),
                                                    ("manual", "Manually, with the Toggle Loft key")])]

    def settings_Headstock(self):
        return [self.when_picker("RemoveHeadstockWhen", [("startup", "As soon as the game starts"), ("song", "Only when in a song")])]

    def settings_Skyline(self):
        return [self.when_picker("ToggleSkylineWhen", [("startup", "As soon as the game starts"), ("song", "Only when in a song")])]

    def settings_Lyrics(self):
        return [self.when_picker("RemoveLyricsWhen", [("startup", "As soon as the game starts"),
                                                      ("manual", "Manually, with the Remove Lyrics key")])]

    def settings_ShowSongTimer(self):
        return [self.when_picker("ShowSongTimerWhen", [("automatic", "Always, in every song"),
                                                       ("manual", "Manually, with the Show Song Timer key")])]

    def settings_CameraDirector(self):
        rows = [self.setting_slider("Zoom", "CameraZoom", 60, 160), self.setting_slider("Height", "CameraHeight", -10, 20),
                self.setting_slider("Side", "CameraSide", -20, 20), self.setting_slider("Tilt", "CameraTilt", -15, 15)]
        game = Gtk.Button(label="Game's View")

        def reset(_):
            for (key, value), row in zip((("CameraZoom", 100), ("CameraHeight", 0), ("CameraSide", 0), ("CameraTilt", 0)), rows):
                row.scale.set_value(value)
        game.connect("clicked", reset)
        last = Gtk.Box(spacing=8)
        last.pack_start(caption(captions.CAMERA), True, True, 0)
        last.pack_end(game, False, False, 0)
        return rows + [last]

    def settings_NashvilleNumbers(self):
        s = catalog.SETTINGS
        return [self.picker("Follow", s, "NashvilleChords", [("song", "The song: its chords throughout, riffs and solos too, and the next one"),
                                                             ("charted", "The part played: its chords, while they ring")]),
                self.picker("Show", s, "NashvilleStyle", [("roman", "Roman numerals: IV, vi, ♭VII"),
                                                          ("numbers", "Nashville numbers: 4, 6m, ♭7")]),
                self.picker("A minor key", s, "NashvilleMinor", [("tonic", "From its own tonic: Am is 1m"),
                                                                 ("relative", "From its relative major: Am is 6m")]),
                self.picker("Chords", s, "NashvilleDetail", [("simple", "Simple, as a chart writes them: ♭VII, V7, Vsus"),
                                                             ("full", "Full, as their notes name them: ♭VII5, V9, Vsus2, Imaj7")]),
                caption(captions.NASHVILLE)]

    def settings_Sunlight(self):
        return [self.when_picker("SunlightMode", [("0", "Off"),
                                                  ("1", "Bright: lifts the picture, every color at one luminance"),
                                                  ("2", "Daylight: in a song, a white highway with dark notes")],
                                 catalog.SETTINGS),
                caption(captions.SUNLIGHT)]

    def settings_SongStems(self):
        installed = self.store.stems_installed
        icon = Gtk.Image.new_from_icon_name("emblem-ok-symbolic" if installed else "dialog-warning-symbolic",
                                            Gtk.IconSize.MENU)
        icon.get_style_context().add_class("good-icon" if installed else "warning-icon")

        def level(text, key):
            return self.slider(text, 0, 100, 5, lambda: self.store.number(key), lambda v: self.store.set_number(key, v),
                               lambda v: "%d%%" % v, label_width=130)
        out = [hbox(icon, label("rs-stems is installed." if installed else "rs-stems isn't installed."), spacer()),
               level("Guitar in the song", "SongStemsGuitarLevel"),
               level("Bass in the song", "SongStemsBassLevel"),
               self.number_field("Keep songs up to", "SongStemsCacheMB", 50, 20000, 50, "MB"),
               caption(captions.STEMS if installed else captions.STEMS_NOT_INSTALLED)]
        return out + (self.stems_gpu() if installed else [])

    # --- Song Stems on the GPU: the helper's gpu.sh, run from here (gpu.py) ---
    def stems_gpu(self):
        """Where the helper separates, with Set Up GPU or Remove; while gpu.sh runs, or after it failed, what it said.
        Nothing for a helper without gpu.sh."""
        stems = os.path.join(self.store.home, library_module.STEMS)
        if not gpu_module.can_set_up(stems):
            return []
        if self.nvidia is None:
            self.nvidia = gpu_module.nvidia_gpu() or ""
            self.gpus = gpu_module.gpus()
        # the GPUs, with an NVIDIA card its driver reports where the kernel listed none; one is the game's, and
        # Vulkan's setup is only for a second
        count = len(self.gpus) + (1 if self.nvidia and "NVIDIA" not in self.gpus else 0)
        vulkan = not self.nvidia and count > 1
        run, now = self.gpu_run, gpu_module.set_up(stems)
        self.gpu_view = None

        def button(title, args, suggested=False):
            b = Gtk.Button(label=title)
            b.set_valign(Gtk.Align.CENTER)
            if suggested:
                b.get_style_context().add_class("suggested-action")
            b.connect("clicked", lambda *_: self.run_gpu_sh(stems, args))
            return b

        def icon(name, kind):
            i = Gtk.Image.new_from_icon_name(name, Gtk.IconSize.MENU)
            i.get_style_context().add_class(kind)
            return i
        out = [Gtk.Separator()]
        if run and run.running:
            spinner = Gtk.Spinner()
            spinner.start()
            stop = Gtk.Button(label="Stop")
            stop.connect("clicked", lambda *_: run.stop())
            out.append(hbox(spinner, label("Taking the GPU's setup away…" if "--remove" in run.args
                                           else "Setting up the GPU…"), spacer(), stop))
        elif now == gpu_module.VULKAN and count < 2:
            out.append(hbox(icon("dialog-warning-symbolic", "warning-icon"),
                            label("Set up for Vulkan, but the only GPU is the one the game draws with, so songs separate "
                                  "on the CPU while it runs.", wrap=True), spacer(), button("Remove", ["--remove"])))
        elif now:
            out.append(hbox(icon("emblem-ok-symbolic", "good-icon"), label("Separates on the GPU: %s." % now, wrap=True),
                            spacer(), button("Remove", ["--remove"])))
        elif self.nvidia:
            out.append(hbox(label("Separates on the CPU. The %s does a song in seconds, once it is set up." % self.nvidia,
                                  wrap=True), spacer(), button("Set Up GPU", [], True)))
        elif vulkan:
            out.append(hbox(label("Separates on the CPU. With %d GPUs (%s), it can use one the game doesn't draw with, "
                                  "once it is set up." % (len(self.gpus), ", ".join(self.gpus)), wrap=True),
                            spacer(), button("Set Up GPU", ["--vulkan"], True)))
        else:
            return out + [caption(captions.STEMS_NO_GPU)]
        failed = run and not run.running and run.status != 0 and not run.stopped
        if failed:
            more = [button("Download NVIDIA's Copies", ["--download"])] if run.status == gpu_module.NEEDS_DOWNLOAD else []
            out.append(hbox(icon("dialog-warning-symbolic", "warning-icon"),
                            label("That didn't work. What it said:", wrap=True), spacer(), *more))
        # what it said: while it runs, when it failed, and after a setup for Vulkan, which says where the model goes
        # with the game on each GPU
        if run and (run.running or failed or (run.status == 0 and "--vulkan" in run.args and now)):
            out.append(self.gpu_output())
        if not now:
            out.append(caption(captions.STEMS_GPU_VULKAN if vulkan else captions.STEMS_GPU))
        return out

    def gpu_output(self):
        """What gpu.sh says, as a terminal would show it, kept at its end as it says more."""
        view = Gtk.TextView(editable=False, cursor_visible=False, monospace=True, wrap_mode=Gtk.WrapMode.WORD_CHAR)
        view.set_left_margin(6), view.set_right_margin(6), view.set_top_margin(4), view.set_bottom_margin(4)
        box = Gtk.ScrolledWindow()
        box.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        box.set_overlay_scrolling(False)  # (as the page's)
        box.set_shadow_type(Gtk.ShadowType.IN)
        box.set_min_content_height(150)
        box.add(view)
        self.gpu_view = view
        self.show_gpu_output()
        return box

    def show_gpu_output(self):
        self.gpu_pending = False
        view, run = self.gpu_view, self.gpu_run
        if view and run:
            buf = view.get_buffer()
            buf.set_text(run.output.text())
            buf.place_cursor(buf.get_end_iter())
            view.scroll_to_mark(buf.get_insert(), 0.0, False, 0.0, 1.0)
        return False

    def run_gpu_sh(self, stems, args):
        if self.gpu_run and self.gpu_run.running:
            return
        try:
            self.gpu_run = gpu_module.Run(stems, args, self.gpu_said, lambda status: GLib.idle_add(self.gpu_done))
        except OSError as e:
            self.set_status("Couldn't run gpu.sh: %s" % e.strerror)
            return
        self.rebuild_stems()

    def gpu_said(self):
        """(On gpu.sh's thread.) It said more: shown in a moment, with whatever else it says by then."""
        if not self.gpu_pending:
            self.gpu_pending = True
            GLib.timeout_add(150, self.show_gpu_output)

    def gpu_done(self):
        run = self.gpu_run
        if run.stopped:
            self.set_status("Stopped: the GPU's setup is as it was")
        elif run.status == 0:
            self.set_status("Song Stems separates on the CPU from the next time the game starts its helper"
                            if "--remove" in run.args else
                            "Song Stems separates on the GPU from the next time the game starts its helper")
        else:
            self.set_status("The GPU isn't set up")
        self.rebuild_stems()
        return False

    def rebuild_stems(self):
        if "SongStems" in self.rows:
            self.rebuild("SongStems")

    def settings_SecondaryMonitor(self):
        def chosen(_, corner):
            self.store.set(catalog.SETTINGS, "SecondaryMonitorXPosition", str(corner[0]))
            self.store.set(catalog.SETTINGS, "SecondaryMonitorYPosition", str(corner[1]))
            GLib.idle_add(self.rebuild, "SecondaryMonitor")
        menu = Gtk.Menu()
        for name, corner in screens():
            item = Gtk.MenuItem(label=name)
            item.connect("activate", chosen, corner)
            menu.append(item)
        menu.show_all()
        choose = Gtk.MenuButton(label="Choose Screen", popup=menu)
        return [hbox(choose, spacer()),
                self.number_field("Left", "SecondaryMonitorXPosition", -20000, 20000, unit="pixels"),
                self.number_field("Top", "SecondaryMonitorYPosition", -20000, 20000, unit="pixels"),
                caption(captions.SECONDARY_MONITOR)]

    def settings_ExtendedRange(self):
        return [self.picker("Lowest string at or below", catalog.SETTINGS, "ExtendedRangeModeAt", catalog.EXTENDED_RANGE_TUNINGS),
                self.picker("Colors", catalog.TOGGLES, "CustomStringColors", [("0", "The game's colorblind colors"), ("1", "ZZ's colors"),
                                                                              ("2", "Your colorblind string colors (Colors)")]),
                self.toggle_check("Drop tunings count from their tuning (C# Drop B at B)", "ExtendedRangeDropTuning"),
                self.toggle_check("A bass charted with its top two strings at E counts by its four", "ExtendedRangeFixBassTuning"),
                caption(captions.EXTENDED_RANGE)]

    def settings_ForceReEnumeration(self):
        every = self.number_field("Check for new songs every", "CheckForNewSongsInterval", 1, 600, unit="seconds", scale=1000)
        every.set_sensitive(self.store.enumeration_mode == "automatic")

        def put(mode):
            self.store.enumeration_mode = mode
            every.set_sensitive(mode == "automatic")
        return [self.when_picker(None, [("manual", "Manually, with the Force ReEnumeration key"),
                                        ("automatic", "Automatically, when songs are added to dlc")],
                                 get=lambda: self.store.enumeration_mode, put=put), every]

    def settings_ForceProfileLoad(self):
        e = self.entry(catalog.TOGGLES, "ProfileToLoad", "The last used one")
        row = Gtk.Box(spacing=8)
        row.pack_start(label("Profile"), False, False, 0)
        row.pack_start(e, True, True, 0)
        return [row, caption(captions.PROFILE_LOAD)]

    def settings_UseCustomNSPTimer(self):
        return [self.number_field("Time between songs in Non-Stop Play", "CustomNSPTimeLimit", 2, 60, 0.1, "seconds", 1000)]

    def settings_RRSpeedAboveOneHundred(self):
        return [self.number_field("Each press changes the speed by", "RRSpeedInterval", 1, 100, unit="%")]

    def settings_OverrideInputVolumeEnabled(self):
        t = catalog.TOGGLES
        device = self.entry(t, "OverrideInputVolumeDevice", "Default input")

        def chosen(_, name):
            device.set_text(name)  # (its own "changed" stores it)
        menu = Gtk.Menu()
        for name in input_names():
            item = Gtk.MenuItem(label=name)
            item.connect("activate", chosen, name)
            menu.append(item)
        if input_names():
            menu.append(Gtk.SeparatorMenuItem())
        default = Gtk.MenuItem(label="Default input")
        default.connect("activate", chosen, "")
        menu.append(default)
        menu.show_all()
        choose = Gtk.MenuButton(label="Choose", popup=menu)
        row = Gtk.Box(spacing=8)
        row.pack_start(label("Device"), False, False, 0)
        row.pack_start(device, True, True, 0)
        row.pack_start(choose, False, False, 0)
        volume = self.slider("Volume", 0, 100, 1, lambda: self.store.number("OverrideInputVolume"),
                             lambda v: self.store.set_number("OverrideInputVolume", v), lambda v: "%d%%" % v)
        return [row, volume, caption(captions.INPUT_VOLUME)]

    def settings_VolumeControl(self):
        return [self.number_field("Each press changes the volume by", "VolumeControlInterval", 1, 100, unit="%")]

    def settings_AllowRewind(self):
        return [self.number_field("Rewind By", "RewindBy", 0, 120, 0.5, "seconds", 1000),
                self.number_field("Rewind Lead Up", "RewindLeadup", 0, 60, 0.5, "seconds", 1000)]

    def settings_AllowLooping(self):
        return [self.number_field("Lead before the loop starts", "LoopingLeadUp", 0, 60, 0.5, "seconds", 1000)]

    def settings_PitchShifter(self):
        out = [self.number_field("Shift the guitar by", "PitchShifterSemitones", -12, 12, unit="semitones"),
               self.number_field("With its A at", "PitchShifterA4", 415, 466, unit="Hz"),
               self.check("Set both for each song from its tuning", self.store.is_on("PitchShifterAuto"),
                          lambda on: (self.store.toggle("PitchShifterAuto", on), GLib.idle_add(self.rebuild, "PitchShifter")))]
        if self.store.is_on("PitchShifterAuto"):
            out += [self.number_field("My guitar is tuned", "PitchShifterGuitarTuning", -12, 12, unit="semitones from standard"),
                    caption(captions.PITCH_AUTO)]
        return out + [caption(captions.PITCH)]

    def settings_BackupProfile(self):
        now = Gtk.Button(label="Back Up Now")
        now.connect("clicked", lambda *_: self.store.back_up_profiles(
            even_if_off=True, done=lambda status: GLib.idle_add(self.set_status, status)))
        show = Gtk.Button(label="Show Backups")
        show.connect("clicked", lambda *_: self.open_folder(
            self.store.backups_folder if os.path.isdir(self.store.backups_folder) else self.store.game_folder))
        return [self.number_field("Backups kept from opening this app", "NumberOfBackups", 1, 500, section=catalog.GUI_SETTINGS),
                hbox(now, show), caption(captions.BACKUPS)]

    def settings_GuitarSpeak(self):
        g = self.grid(12, 4)
        notes = [("0", "None")] + [(str(m), "%s (%d)" % (catalog.note_name(m), m)) for m in range(24, 97)]
        for i, (name, key) in enumerate(catalog.GUITAR_SPEAK_KEYS):
            g.attach(label(name), 0, i, 1, 1)
            g.attach(self.picker("", catalog.GUITAR_SPEAK, key, notes, 130), 1, i, 1, 1)
        tuners = self.check("Also in the tuners (wrong notes can get in the way of tuning)",
                            self.store.value(catalog.GUITAR_SPEAK, "GuitarSpeakWhileTuning").lower() == "on",
                            lambda on: self.store.set(catalog.GUITAR_SPEAK, "GuitarSpeakWhileTuning", "on" if on else "off"))
        return [g, tuners, caption(captions.GUITAR_SPEAK)]

    def settings_MoreSongLists(self):
        return [self.number_field("Song lists in each profile", "NumberOfSongLists", 6, 20), caption(captions.MORE_SONG_LISTS)]

    def settings_CustomSongListTitles(self):
        def titles(lists):
            g = self.grid(12, 4)
            for i, n in enumerate(lists):
                g.attach(label("Song List %d" % n), 0, i, 1, 1)
                e = self.entry(catalog.SONG_LIST_TITLES, "SongListTitle_%d" % n, "SONG LIST %d" % n)
                e.set_hexpand(True)
                g.attach(e, 1, i, 1, 1)
            return g
        more = Gtk.Expander(label="Song lists 7 to 20")
        inner = titles(range(7, 21))
        inner.set_margin_top(4)
        more.add(inner)
        return [titles(range(1, 7)), more, caption(captions.SONG_LIST_TITLES)]

    def settings_CustomTunings(self):
        section = catalog.CUSTOM_TUNINGS
        tunings = self.store.entries(section)
        g = self.grid(6, 4)
        for c, text in enumerate(["Name"] + catalog.STRING_NAMES + ["Notes"]):
            g.attach(label(text, "caption"), c, 0, 1, 1)

        def put(i, key=None, string=None, value=None, notes=None):
            if self.loading:
                return
            all_ = [list(t) for t in self.store.entries(section)]
            if i >= len(all_):
                return
            if key is not None:  # a name can't hold '=', nor start like a comment or a section
                all_[i][0] = key.replace("=", "").lstrip(";#[ ")
            else:
                strings = catalog.tuning_strings(all_[i][1]) or [0] * 6
                strings[string] = max(-24, min(24, int(value)))
                all_[i][1] = catalog.tuning_value(strings)
                notes.set_text(catalog.tuning_notes(strings))
            self.store.set_entries(section, [tuple(t) for t in all_])
            self.after_change()

        def remove(i):
            all_ = self.store.entries(section)
            del all_[i]
            self.store.set_entries(section, all_)
            self.rebuild("CustomTunings")
        for i, (name, value) in enumerate(tunings):
            strings = catalog.tuning_strings(value)
            notes = label(catalog.tuning_notes(strings) if strings else "not six numbers", "caption")
            e = Gtk.Entry()
            e.set_text(name)
            e.set_width_chars(14)
            e.connect("changed", lambda w, i=i: put(i, key=w.get_text()))
            g.attach(e, 0, i + 1, 1, 1)
            for s in range(6):  # a small field each, as the Mac's: six steppers would not fit the row
                field = Gtk.Entry()
                field.set_width_chars(3), field.set_max_width_chars(3)
                field.set_alignment(1.0)
                field.set_text(str((strings or [0] * 6)[s]))

                def typed(w, i=i, s=s, notes=notes):
                    try:
                        put(i, string=s, value=int(w.get_text().strip()), notes=notes)
                    except ValueError:
                        pass  # not a number yet (empty, a lone minus): the file keeps what it has
                field.connect("changed", typed)
                g.attach(field, s + 1, i + 1, 1, 1)
            g.attach(notes, 7, i + 1, 1, 1)
            minus = Gtk.Button.new_from_icon_name("list-remove-symbolic", Gtk.IconSize.MENU)
            minus.set_relief(Gtk.ReliefStyle.NONE)
            minus.set_tooltip_text("Remove this tuning")
            minus.connect("clicked", lambda _, i=i: remove(i))
            g.attach(minus, 8, i + 1, 1, 1)
        have = {name.lower() for name, _ in tunings}
        missing = [(n, s) for n, s in catalog.COMMON_TUNINGS if n.lower() not in have]
        add = Gtk.Button(label="Add Tuning")
        add.connect("clicked", lambda *_: (self.store.set_entries(section, self.store.entries(section) + [("New Tuning", "0 0 0 0 0 0")]),
                                           self.rebuild("CustomTunings")))
        common = Gtk.Button(label="Add Common Tunings")
        common.set_sensitive(bool(missing))
        common.set_tooltip_text(", ".join(n for n, _ in missing))
        common.connect("clicked", lambda *_: (self.store.set_entries(
            section, self.store.entries(section) + [(n, catalog.tuning_value(s)) for n, s in missing]), self.rebuild("CustomTunings")))
        return [g, hbox(add, common), caption(captions.TUNINGS)]

    def settings_DefaultTones(self):
        tones = self.store.profile_tones()

        def picker(key, names):
            current = self.store.value(catalog.DEFAULT_TONES, key)
            options = [("", "The game's tone")] + [(n, n) for n in names]
            if current and current not in names:
                options.append((current, "%s (not in the profiles)" % current))
            return self.picker("", catalog.DEFAULT_TONES, key, options, 240)
        g = self.grid(12, 4)
        for i, (name, key, bass) in enumerate(catalog.TONE_SLOTS):
            g.attach(label(name), 0, i, 1, 1)
            g.attach(picker(key, [n for n, b in tones if b == bass]), 1, i, 1, 1)
        arcade = self.grid(12, 4)
        arcade.set_margin_top(4)
        for i, (name, key) in enumerate(catalog.GUITARCADE_TONES):
            arcade.attach(label(name), 0, i, 1, 1)
            arcade.attach(picker(key, [n for n, b in tones if not b]), 1, i, 1, 1)
        more = Gtk.Expander(label="Guitarcade")
        more.add(arcade)
        return [g, more, caption(("" if tones else captions.TONES_NONE) + captions.TONES)]

    def settings_CustomStringColors(self):
        return [self.string_color_grid("string")]

    def settings_SeparateNoteColors(self):
        return [self.string_color_grid("note")]

    def settings_CustomHighwayColors(self):
        g = self.grid(12)
        for i, (name, key) in enumerate(catalog.HIGHWAY_COLORS):
            g.attach(label(name), 0, i, 1, 1)
            g.attach(self.color_cell(catalog.HIGHWAY_COLORS_SECTION, key, "808080"), 1, i, 1, 1)
        return [g, caption(captions.HIGHWAY)]

    def settings_SevenString(self):
        seven, store = catalog.SEVEN_STRING, self.store
        on_off = lambda key: store.value(seven, key).lower() != "off"                       # on unless it says off
        flag = lambda key: (store.ini.value(seven, key) or "1").lower() not in ("0", "off", "false", "no")
        g = self.grid()
        g.attach(label("Normal", "caption"), 1, 0, 1, 1)
        g.attach(label("Colorblind", "caption"), 2, 0, 1, 1)
        cells = []
        for row, (name, key, fallback, back) in enumerate((("Low B string", "string6", catalog.LOW_B_COLOR, "Back to light grey"),
                                                           ("String 7 (8-string's F#)", "string7", catalog.LOW_F7_COLOR, "Back to pink"))):
            g.attach(label(name), 0, row + 1, 1, 1)
            normal = self.color_cell(seven, key + "_N", fallback, False, back)
            blind = self.color_cell(seven, key + "_CB", lambda k=key, f=fallback: store.color_value(seven, k + "_N") or f, False,
                                    "Back to the normal color")
            cells.append((normal, blind))
            g.attach(normal, 1, row + 1, 1, 1)
            g.attach(blind, 2, row + 1, 1, 1)
        for normal, blind in cells:  # a colorblind well with no color of its own follows the normal one
            for child in normal.get_children():
                if isinstance(child, (Gtk.ColorButton, Gtk.Button)):
                    child.connect("color-set" if isinstance(child, Gtk.ColorButton) else "clicked", lambda *_: blind.draw())
        out = [g, self.check("With Extended Range on, the low B takes its low string color", on_off("ExtendedRangeColor"),
                             lambda on: store.set(seven, "ExtendedRangeColor", "on" if on else "off")),
               self.check("A six-string bass's high C in the B string's color (off: the high e's)", flag("bass_high_c_b"),
                          lambda on: store.set(seven, "bass_high_c_b", "1" if on else "0")),
               Gtk.Separator(), label("String spacing on the neck", "caption")]
        for name, key in catalog.SPACING_KEYS:
            out.append(self.slider(name, 0, 4, 0.1, lambda k=key: catalog.spacing_slider(store.ini.value(seven, k) or ""),
                                   lambda v, k=key: store.set(seven, k, catalog.spacing_text(v)),
                                   lambda v: "Standard" if v < 0.5 else "%.1f" % v, 110, 70, True))
        for text, key in (("Draw the added strings (7th and 8th, a bass's low B and high C; needs a game restart)", "string7_line"),
                          ("Chord diagrams with a 7th row (needs a game restart)", "diagrams7"),
                          ("Tuner: hear the lowest string of an extended guitar or bass, no wrong-instrument warning in 7-string "
                           "Drop A, A and G Standard", "lowrange")):
            out.append(self.check(text, flag(key), lambda on, k=key: store.set(seven, k, "1" if on else "0")))
        out += [Gtk.Separator(),
                self.picker("A 7- or 8-note chord counts as played", seven, "ChordWideMisses",
                            [("0", "Only with every note"), ("1", "With up to one note missed"), ("2", "With up to two notes missed")]),
                Gtk.Separator()]
        example = label("", "mono")

        def draw_example(*_):
            prefix, suffix = store.value(seven, "TuningNamePrefix").upper(), store.value(seven, "TuningNameSuffix").upper()
            example.set_text((prefix + " " if prefix else "") + "B STANDARD" + (" " + suffix if suffix else ""))
        before, after = self.entry(seven, "TuningNamePrefix", width=9), self.entry(seven, "TuningNameSuffix", width=9)
        before.connect("changed", draw_example), after.connect("changed", draw_example)
        draw_example()
        names = hbox(label("Before"), before, label("After"), after, example)
        names.set_sensitive(on_off("TuningNames"))
        out += [self.check("Names for 7- and 8-string and 5- and 6-string bass tunings", on_off("TuningNames"),
                           lambda on: (store.set(seven, "TuningNames", "on" if on else "off"), names.set_sensitive(on))),
                names, Gtk.Separator()]

        def wood_value():
            try:
                return float(store.value(seven, "Headstock7Wood"))
            except ValueError:
                return 0.6
        wood = self.slider("Its wood", 0.05, 1, 0.05, wood_value, lambda v: store.set(seven, "Headstock7Wood", "%.2f" % v),
                           lambda v: "%.2f" % v, 60, 44, True)
        wood.set_sensitive(on_off("Headstock7"))
        out += [self.check("Headstocks with the extra pegs (7- and 8-string guitar, 5- and 6-string bass)", on_off("Headstock7"),
                           lambda on: (store.set(seven, "Headstock7", "on" if on else "off"), wood.set_sensitive(on))),
                wood, caption(captions.SEVEN_STRING)]
        return out


def screenshot(window, path):
    """The window's picture as a PNG, for looking at it where no one is at the screen; then the app ends."""
    def take():
        w = window.get_window()
        pixbuf = Gdk.pixbuf_get_from_window(w, 0, 0, w.get_width(), w.get_height())
        pixbuf.savev(path, "png", [], [])
        os._exit(0)
    GLib.timeout_add(900, take)


def main(argv=None):
    parser = argparse.ArgumentParser(description="Re-ARMed Mods: the mods' installer and settings")
    parser.add_argument("--game-folder", help="the RS Re-ARMed game folder to show, without changing the saved one")
    parser.add_argument("--screenshot", help=argparse.SUPPRESS)
    parser.add_argument("--page", help=argparse.SUPPRESS)
    parser.add_argument("--search", help=argparse.SUPPRESS)
    parser.add_argument("--scroll", type=float, default=0, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    GLib.set_prgname("rearmed-mods")  # the window's name to the desktop: its menu entry's (rearmed-mods --menu)
    GLib.set_application_name(TITLE)
    try:
        Gtk.Window.set_default_icon_from_file(os.path.join(HERE, "..", "..", "gui", "icon", "AppIcon.svg"))
    except GLib.Error:
        pass  # (a copy without the Mac app's folder: the desktop's own icon)
    store = SettingsStore(args.game_folder)
    app = App(store, library_module.ModsLibrary())
    if args.page:
        for row in app.sidebar.get_children():
            if getattr(row, "page", None) == args.page:
                app.sidebar.select_row(row)
    if args.search:
        app.search.set_text(args.search)
    app.show_all()
    app.draw_badges()
    if args.screenshot:
        if args.scroll:
            GLib.timeout_add(500, lambda: app.scroller.get_vadjustment().set_value(args.scroll) and False)
        screenshot(app, args.screenshot)
    Gtk.main()
    return 0


if __name__ == "__main__":
    sys.exit(main())
