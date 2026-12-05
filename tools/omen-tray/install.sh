#!/bin/sh
# Install the OMEN keyboard tray app for the current user (no root needed).
# Usage: ./install.sh [--autostart]   |   ./install.sh --uninstall
set -e
here=$(cd "$(dirname "$0")" && pwd)
bin="$HOME/.local/bin/omen-tray"
apps="$HOME/.local/share/applications/omen-tray.desktop"
auto="$HOME/.config/autostart/omen-tray.desktop"

if [ "$1" = "--uninstall" ]; then
	rm -f "$bin" "$apps" "$auto"
	echo "Removed omen-tray."
	exit 0
fi

python3 -c 'import PyQt6' 2>/dev/null || {
	echo "PyQt6 is missing. Install it first, e.g.:"
	echo "  Arch:   sudo pacman -S python-pyqt6"
	echo "  Fedora: sudo dnf install python3-pyqt6"
	echo "  Debian: sudo apt install python3-pyqt6"
	exit 1
}

install -Dm755 "$here/omen_tray.py" "$bin"
install -Dm644 "$here/omen-tray.desktop" "$apps"
if [ "$1" = "--autostart" ]; then
	install -Dm644 "$here/omen-tray.desktop" "$auto"
	echo "Enabled autostart."
fi
echo "Installed to $bin. Start it from the app menu or run: omen-tray"
