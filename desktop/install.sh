#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_SRC="$SCRIPT_DIR/build/evwlite"

if [[ ! -x "$BIN_SRC" ]]; then
    echo "Binaire introuvable: $BIN_SRC"
    echo "Compilez d'abord avec:"
    echo "  cmake -S \"$SCRIPT_DIR\" -B \"$SCRIPT_DIR/build\" -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build \"$SCRIPT_DIR/build\""
    exit 1
fi

mkdir -p "$HOME/.local/bin" \
         "$HOME/.local/share/applications" \
         "$HOME/.local/share/icons/hicolor/scalable/apps" \
         "$HOME/.local/share/icons/hicolor/256x256/apps"

install -m 755 "$BIN_SRC" "$HOME/.local/bin/evwlite"
install -m 644 "$SCRIPT_DIR/packaging/evwlite.svg" "$HOME/.local/share/icons/hicolor/scalable/apps/evwlite.svg"
install -m 644 "$SCRIPT_DIR/packaging/evwlite.png" "$HOME/.local/share/icons/hicolor/256x256/apps/evwlite.png"
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t "$HOME/.local/share/icons/hicolor" 2>/dev/null || true
fi
sed "s|^Exec=evwlite$|Exec=$HOME/.local/bin/evwlite|" "$SCRIPT_DIR/packaging/evwlite.desktop" > "$HOME/.local/share/applications/evwlite.desktop"
chmod 644 "$HOME/.local/share/applications/evwlite.desktop"

echo "EVWLite installé dans $HOME/.local/bin/evwlite"
