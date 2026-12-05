#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3
"""
HP OMEN RGB Keyboard - system tray app.

Talks to the omen-rgb-keyboard driver through its sysfs attributes in
rgb_zones/. Writing them needs no root once the udev rule from
install-udev-rules.sh is installed and the user is in the 'input' group.

Set OMEN_RGB_SYSFS to point the app at another directory (for testing).
"""

import os
import sys
from pathlib import Path

from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtGui import QAction, QActionGroup, QColor, QIcon, QPainter, QPixmap
from PyQt6.QtWidgets import (
    QApplication,
    QColorDialog,
    QComboBox,
    QDialog,
    QFormLayout,
    QGridLayout,
    QGroupBox,
    QHBoxLayout,
    QLabel,
    QMenu,
    QMessageBox,
    QPushButton,
    QSlider,
    QSystemTrayIcon,
    QVBoxLayout,
)

SYSFS = Path(os.environ.get(
    "OMEN_RGB_SYSFS", "/sys/devices/platform/omen-rgb-keyboard/rgb_zones"))

ZONES = 4
MODES = ["static", "breathing", "rainbow", "wave", "pulse", "chase",
         "sparkle", "candle", "aurora", "disco", "gradient", "spectrum"]
PRESETS = [
    ("Red", "#FF0000"), ("Orange", "#FF8000"), ("Yellow", "#FFFF00"),
    ("Green", "#00FF00"), ("Cyan", "#00FFFF"), ("Blue", "#0000FF"),
    ("Purple", "#8000FF"), ("Pink", "#FF00A0"), ("White", "#FFFFFF"),
]
BRIGHTNESS_STEPS = [0, 25, 50, 75, 100]


class Keyboard:
    """Thin wrapper around the driver's sysfs files."""

    def __init__(self, base: Path):
        self.base = base

    def available(self) -> bool:
        return (self.base / "all").exists()

    def _read(self, name: str) -> str:
        try:
            return (self.base / name).read_text().strip()
        except OSError:
            return ""

    def _write(self, name: str, value) -> None:
        # Raises OSError (e.g. PermissionError) for the caller to report.
        (self.base / name).write_text(f"{value}\n")

    def zone(self, i: int) -> QColor:
        raw = self._read(f"zone{i:02d}")
        c = QColor(raw if raw.startswith("#") else f"#{raw}")
        return c if c.isValid() else QColor("#000000")

    def set_zone(self, i: int, color: QColor) -> None:
        self._write(f"zone{i:02d}", color.name()[1:].upper())

    def set_all(self, color: QColor) -> None:
        self._write("all", color.name()[1:].upper())

    def brightness(self) -> int:
        try:
            return int(self._read("brightness"))
        except ValueError:
            return 0

    def set_brightness(self, value: int) -> None:
        self._write("brightness", max(0, min(100, int(value))))

    def mode(self) -> str:
        return self._read("animation_mode")

    def set_mode(self, mode: str) -> None:
        self._write("animation_mode", mode)

    def speed(self) -> int:
        try:
            return int(self._read("animation_speed"))
        except ValueError:
            return 5

    def set_speed(self, value: int) -> None:
        self._write("animation_speed", max(1, min(10, int(value))))


def zone_icon(colors, size=64) -> QIcon:
    """Four vertical stripes, one per zone, like the keyboard itself."""
    pix = QPixmap(size, size)
    pix.fill(Qt.GlobalColor.transparent)
    p = QPainter(pix)
    p.setRenderHint(QPainter.RenderHint.Antialiasing)
    h = size * 0.6
    top = (size - h) / 2
    w = size / len(colors)
    for i, c in enumerate(colors):
        p.fillRect(int(i * w), int(top), int(w) + 1, int(h), c)
    p.setPen(QColor("#202020"))
    p.drawRoundedRect(0, int(top), size - 1, int(h), 4, 4)
    p.end()
    return QIcon(pix)


class ColorButton(QPushButton):
    def __init__(self, color: QColor, parent=None):
        super().__init__(parent)
        self.setMinimumSize(64, 36)
        self.set_color(color)

    def set_color(self, color: QColor) -> None:
        self.color = color
        text = "#000000" if color.lightness() > 128 else "#FFFFFF"
        self.setText(color.name().upper())
        self.setStyleSheet(
            f"background-color: {color.name()}; color: {text}; "
            "border: 1px solid #444; border-radius: 4px;")


class SettingsDialog(QDialog):
    def __init__(self, app: "TrayApp"):
        super().__init__()
        self.app = app
        self.kb = app.kb
        self._loading = True
        self.setWindowTitle("OMEN Keyboard Lighting")
        self.setWindowIcon(app.tray.icon())

        layout = QVBoxLayout(self)

        # Zone colours
        zones_box = QGroupBox("Zones")
        grid = QGridLayout(zones_box)
        self.zone_buttons = []
        for i in range(ZONES):
            grid.addWidget(QLabel(f"Zone {i + 1}"), 0, i,
                           alignment=Qt.AlignmentFlag.AlignCenter)
            btn = ColorButton(self.kb.zone(i))
            btn.clicked.connect(lambda _=False, z=i: self.pick_zone(z))
            grid.addWidget(btn, 1, i)
            self.zone_buttons.append(btn)
        all_btn = QPushButton("Set all zones…")
        all_btn.clicked.connect(self.pick_all)
        grid.addWidget(all_btn, 2, 0, 1, ZONES)
        layout.addWidget(zones_box)

        # Brightness / mode / speed
        form = QFormLayout()
        self.brightness = QSlider(Qt.Orientation.Horizontal)
        self.brightness.setRange(0, 100)
        self.brightness_label = QLabel()
        bl = QHBoxLayout()
        bl.addWidget(self.brightness)
        bl.addWidget(self.brightness_label)
        form.addRow("Brightness", bl)

        self.mode = QComboBox()
        self.mode.addItems(MODES)
        form.addRow("Animation", self.mode)

        self.speed = QSlider(Qt.Orientation.Horizontal)
        self.speed.setRange(1, 10)
        self.speed_label = QLabel()
        sl = QHBoxLayout()
        sl.addWidget(self.speed)
        sl.addWidget(self.speed_label)
        form.addRow("Speed", sl)
        layout.addLayout(form)

        close = QPushButton("Close")
        close.clicked.connect(self.hide)
        layout.addWidget(close, alignment=Qt.AlignmentFlag.AlignRight)

        # Every write makes the driver save its state to disk, so slider
        # changes are debounced instead of written on every tick.
        self._b_timer = QTimer(self, singleShot=True, interval=150)
        self._b_timer.timeout.connect(
            lambda: self.app.apply(self.kb.set_brightness, self.brightness.value()))
        self._s_timer = QTimer(self, singleShot=True, interval=150)
        self._s_timer.timeout.connect(
            lambda: self.app.apply(self.kb.set_speed, self.speed.value()))

        self.brightness.valueChanged.connect(self._brightness_moved)
        self.speed.valueChanged.connect(self._speed_moved)
        self.mode.currentTextChanged.connect(
            lambda m: self.app.apply(self.kb.set_mode, m))

        self.refresh()

    def _brightness_moved(self, v):
        self.brightness_label.setText(f"{v:3d}%")
        if not self._loading:
            self._b_timer.start()

    def _speed_moved(self, v):
        self.speed_label.setText(f"{v:2d}")
        if not self._loading:
            self._s_timer.start()

    def refresh(self):
        """Re-read the driver so the dialog matches the keyboard."""
        # Flush pending slider writes first so they are not lost.
        for timer in (self._b_timer, self._s_timer):
            if timer.isActive():
                timer.stop()
                timer.timeout.emit()
        self._loading = True
        for i, btn in enumerate(self.zone_buttons):
            btn.set_color(self.kb.zone(i))
        self.brightness.setValue(self.kb.brightness())
        self._brightness_moved(self.brightness.value())
        mode = self.kb.mode()
        if mode in MODES:
            self.mode.blockSignals(True)
            self.mode.setCurrentText(mode)
            self.mode.blockSignals(False)
        self.speed.setValue(self.kb.speed())
        self._speed_moved(self.speed.value())
        self._loading = False

    def pick_zone(self, i):
        color = QColorDialog.getColor(self.zone_buttons[i].color, self,
                                      f"Zone {i + 1} colour")
        if color.isValid() and self.app.apply(self.kb.set_zone, i, color):
            self.refresh()

    def pick_all(self):
        color = QColorDialog.getColor(self.zone_buttons[0].color, self,
                                      "Colour for all zones")
        if color.isValid() and self.app.apply(self.kb.set_all, color):
            self.refresh()

    def showEvent(self, event):
        self.refresh()
        super().showEvent(event)


class TrayApp:
    def __init__(self, qapp: QApplication):
        self.qapp = qapp
        self.kb = Keyboard(SYSFS)
        self.tray = QSystemTrayIcon()
        self.tray.setToolTip("OMEN Keyboard Lighting")
        self.dialog = None

        self.menu = QMenu()
        self.menu.aboutToShow.connect(self.sync_menu)
        self.tray.setContextMenu(self.menu)
        self.tray.activated.connect(self.on_activated)
        self.build_menu()
        self.update_icon()
        self.tray.show()

        # Pick up changes made elsewhere (Fn-F4, shell, KDE brightness OSD).
        self.poll = QTimer(interval=3000)
        self.poll.timeout.connect(self.update_icon)
        self.poll.start()

    # -- helpers ---------------------------------------------------------

    def apply(self, fn, *args) -> bool:
        try:
            fn(*args)
        except PermissionError:
            self.error(
                "No permission to write the keyboard settings.\n\n"
                "Install the udev rule (sudo ./install-udev-rules.sh) and "
                "make sure your user is in the 'input' group, then log out "
                "and back in.")
            return False
        except OSError as e:
            self.error(f"Could not change the keyboard setting:\n{e}")
            return False
        self.update_icon()
        return True

    def error(self, text):
        QMessageBox.warning(None, "OMEN Keyboard Lighting", text)

    def update_icon(self):
        colors = [self.kb.zone(i) for i in range(ZONES)]
        if self.kb.brightness() == 0:
            colors = [QColor("#3a3a3a")] * ZONES
        self.tray.setIcon(zone_icon(colors))
        self.tray.setToolTip(
            f"OMEN Keyboard: {self.kb.mode() or '?'}, "
            f"{self.kb.brightness()}% brightness")

    # -- menu ------------------------------------------------------------

    def build_menu(self):
        m = self.menu
        m.addAction("Settings…", self.show_settings)
        m.addSeparator()

        color_menu = m.addMenu("Colour (all zones)")
        for name, hexval in PRESETS:
            c = QColor(hexval)
            color_menu.addAction(zone_icon([c] * ZONES, 16), name,
                                 lambda c=c: self.set_all_static(c))
        color_menu.addSeparator()
        color_menu.addAction("Custom…", self.pick_all)

        self.brightness_menu = m.addMenu("Brightness")
        self.brightness_group = QActionGroup(self.brightness_menu)
        for v in BRIGHTNESS_STEPS:
            a = QAction("Off" if v == 0 else f"{v}%", self.brightness_menu,
                        checkable=True)
            a.setData(v)
            a.triggered.connect(lambda _=False, v=v: self.apply(self.kb.set_brightness, v))
            self.brightness_group.addAction(a)
            self.brightness_menu.addAction(a)

        self.mode_menu = m.addMenu("Animation")
        self.mode_group = QActionGroup(self.mode_menu)
        for mode in MODES:
            a = QAction(mode.capitalize(), self.mode_menu, checkable=True)
            a.setData(mode)
            a.triggered.connect(lambda _=False, md=mode: self.apply(self.kb.set_mode, md))
            self.mode_group.addAction(a)
            self.mode_menu.addAction(a)

        m.addSeparator()
        m.addAction("Quit", self.qapp.quit)

    def sync_menu(self):
        b = self.kb.brightness()
        for a in self.brightness_group.actions():
            a.setChecked(a.data() == b)
        mode = self.kb.mode()
        for a in self.mode_group.actions():
            a.setChecked(a.data() == mode)

    def on_activated(self, reason):
        if reason == QSystemTrayIcon.ActivationReason.Trigger:
            self.show_settings()

    def show_settings(self):
        if self.dialog is None:
            self.dialog = SettingsDialog(self)
        self.dialog.show()
        self.dialog.raise_()
        self.dialog.activateWindow()

    def set_all_static(self, color: QColor):
        if self.kb.mode() not in ("static", "breathing", "pulse"):
            # Modes like rainbow ignore the zone colours; make the pick visible.
            if not self.apply(self.kb.set_mode, "static"):
                return
        if self.kb.brightness() == 0:
            self.apply(self.kb.set_brightness, 100)
        self.apply(self.kb.set_all, color)

    def pick_all(self):
        color = QColorDialog.getColor(self.kb.zone(0), None, "Colour for all zones")
        if color.isValid():
            self.set_all_static(color)


def main():
    qapp = QApplication(sys.argv)
    qapp.setApplicationName("omen-tray")
    qapp.setDesktopFileName("omen-tray")
    qapp.setQuitOnLastWindowClosed(False)

    if not QSystemTrayIcon.isSystemTrayAvailable():
        QMessageBox.critical(None, "OMEN Keyboard Lighting",
                             "No system tray is available.")
        return 1
    if not Keyboard(SYSFS).available():
        QMessageBox.critical(
            None, "OMEN Keyboard Lighting",
            f"The omen-rgb-keyboard driver is not loaded\n({SYSFS} not found).")
        return 1

    _app = TrayApp(qapp)
    return qapp.exec()


if __name__ == "__main__":
    sys.exit(main())
