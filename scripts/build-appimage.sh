#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="${1:-${EVWLITE_VERSION:-1.0.0}}"
VERSION="${VERSION#v}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/dist}"
TOOLS_DIR="${TOOLS_DIR:-$ROOT_DIR/.cache/appimage-tools}"
JOBS="${EVWLITE_JOBS:-4}"

QMAKE_BIN="${QMAKE:-}"
if [[ -z "$QMAKE_BIN" && -n "${Qt6_DIR:-}" && -x "$Qt6_DIR/../../../bin/qmake6" ]]; then
  QMAKE_BIN="$(readlink -f "$Qt6_DIR/../../../bin/qmake6")"
elif [[ -z "$QMAKE_BIN" && -n "${QT_ROOT_DIR:-}" && -x "$QT_ROOT_DIR/bin/qmake6" ]]; then
  QMAKE_BIN="$QT_ROOT_DIR/bin/qmake6"
elif [[ -z "$QMAKE_BIN" ]]; then
  QMAKE_BIN="$(command -v qmake6 || command -v qmake || true)"
fi

if [[ -z "$QMAKE_BIN" || ! -x "$QMAKE_BIN" ]]; then
  echo "Erreur: qmake6 introuvable (définissez QMAKE ou QT_ROOT_DIR)." >&2
  exit 1
fi

QT_LIBEXEC="$("$QMAKE_BIN" -query QT_INSTALL_LIBEXECS)"
QT_DATA="$("$QMAKE_BIN" -query QT_INSTALL_DATA)"
QT_TRANSLATIONS="$("$QMAKE_BIN" -query QT_INSTALL_TRANSLATIONS)"
QT_PLUGINS="$("$QMAKE_BIN" -query QT_INSTALL_PLUGINS)"
QT_LIBS="$("$QMAKE_BIN" -query QT_INSTALL_LIBS)"
QT_PREFIX="$("$QMAKE_BIN" -query QT_INSTALL_PREFIX)"

WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT

BUILD_DIR="$WORK_DIR/build"
APPDIR="$WORK_DIR/AppDir"
mkdir -p "$OUT_DIR" "$TOOLS_DIR" "$APPDIR"

cmake -S "$ROOT_DIR/desktop" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr \
  -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
  -DEVWLITE_VERSION="$VERSION" \
  -DEVWLITE_MARCH="x86-64" \
  -DEVWLITE_TUNE="generic"
cmake --build "$BUILD_DIR" -j"$JOBS"
ctest --test-dir "$BUILD_DIR" --output-on-failure
DESTDIR="$APPDIR" cmake --install "$BUILD_DIR"

# Download linuxdeploy + Qt plugin + appimagetool if not cached
download_tool() {
  local name="$1"
  local url="$2"
  local dest="$TOOLS_DIR/$name"
  if [[ ! -x "$dest" ]]; then
    curl -fsSL "$url" -o "$dest"
    chmod +x "$dest"
  fi
  echo "$dest"
}

LINUXDEPLOY="$(download_tool linuxdeploy-x86_64.AppImage \
  https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage)"
LINUXDEPLOY_QT="$(download_tool linuxdeploy-plugin-qt-x86_64.AppImage \
  https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage)"
APPIMAGETOOL="$(download_tool appimagetool-x86_64.AppImage \
  https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage)"

# Bundle QtWebEngine runtime binary, resources, and locales explicitly
mkdir -p "$APPDIR/usr/libexec" "$APPDIR/usr/resources" "$APPDIR/usr/translations"
if [[ -x "$QT_LIBEXEC/QtWebEngineProcess" ]]; then
  cp -L "$QT_LIBEXEC/QtWebEngineProcess" "$APPDIR/usr/libexec/QtWebEngineProcess"
  chmod +x "$APPDIR/usr/libexec/QtWebEngineProcess"
else
  echo "Erreur: QtWebEngineProcess introuvable dans $QT_LIBEXEC" >&2
  exit 1
fi

for res_candidate in "$QT_DATA/resources" "$QT_PREFIX/resources"; do
  if [[ -d "$res_candidate" ]]; then
    cp -a "$res_candidate/." "$APPDIR/usr/resources/"
    break
  fi
done
if [[ -d "$QT_TRANSLATIONS/qtwebengine_locales" ]]; then
  cp -a "$QT_TRANSLATIONS/qtwebengine_locales" "$APPDIR/usr/translations/"
fi

# Run linuxdeploy + qt plugin (APPIMAGE_EXTRACT_AND_RUN=1 avoids requiring FUSE in CI)
export APPIMAGE_EXTRACT_AND_RUN=1
export NO_STRIP=1
export QMAKE="$QMAKE_BIN"
export LD_LIBRARY_PATH="${QT_LIBS}${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
EXTRA_PLUGINS_LIST=()
for plugin_dir in platforms xcbglintegrations wayland-graphics-integration-client wayland-decoration-client wayland-shell-integration imageformats iconengines tls networkinformation platforminputcontexts; do
  if [[ -d "$QT_PLUGINS/$plugin_dir" ]]; then
    EXTRA_PLUGINS_LIST+=("$plugin_dir")
  fi
done
export EXTRA_QT_PLUGINS="$(IFS=';'; echo "${EXTRA_PLUGINS_LIST[*]}")"
export PATH="$TOOLS_DIR:$PATH"

"$LINUXDEPLOY" \
  --appdir "$APPDIR" \
  --executable "$APPDIR/usr/bin/evwlite" \
  --executable "$APPDIR/usr/libexec/QtWebEngineProcess" \
  --desktop-file "$APPDIR/usr/share/applications/evwlite.desktop" \
  --icon-file "$APPDIR/usr/share/icons/hicolor/scalable/apps/evwlite.svg" \
  --plugin qt

# Ensure qt.conf points Qt & QtWebEngine to bundled AppDir paths
cat > "$APPDIR/usr/bin/qt.conf" <<'EOF'
[Paths]
Prefix = ..
Plugins = plugins
Libraries = lib
LibraryExecutables = libexec
Data = .
Translations = translations
EOF
cp "$APPDIR/usr/bin/qt.conf" "$APPDIR/usr/libexec/qt.conf"

# Custom AppRun setting QtWebEngine resource/process paths cleanly
# Remove linuxdeploy's AppRun -> usr/bin/evwlite symlink first so we don't overwrite the ELF binary!
rm -f "$APPDIR/AppRun"
cat > "$APPDIR/AppRun" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
HERE="$(dirname "$(readlink -f "$0")")"
export PATH="$HERE/usr/bin:$HERE/usr/libexec:$PATH"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$HERE/usr/plugins"
export QTWEBENGINEPROCESS_PATH="$HERE/usr/libexec/QtWebEngineProcess"
export QTWEBENGINE_RESOURCES_PATH="$HERE/usr/resources"
export QTWEBENGINE_LOCALES_PATH="$HERE/usr/translations/qtwebengine_locales"
export XDG_DATA_DIRS="$HERE/usr/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
exec "$HERE/usr/bin/evwlite" "$@"
EOF
chmod +x "$APPDIR/AppRun"

rm -f "$APPDIR/evwlite.svg" "$APPDIR/evwlite.png" "$APPDIR/.DirIcon" "$APPDIR/evwlite.desktop"
cp "$APPDIR/usr/share/icons/hicolor/scalable/apps/evwlite.svg" "$APPDIR/evwlite.svg"
cp "$APPDIR/usr/share/icons/hicolor/256x256/apps/evwlite.png" "$APPDIR/evwlite.png"
cp "$APPDIR/usr/share/icons/hicolor/256x256/apps/evwlite.png" "$APPDIR/.DirIcon"
cp "$APPDIR/usr/share/applications/evwlite.desktop" "$APPDIR/evwlite.desktop"

if ! file "$APPDIR/usr/bin/evwlite" | grep -q ELF; then
  echo "Erreur: $APPDIR/usr/bin/evwlite n'est pas un binaire ELF valide." >&2
  exit 1
fi

OUT_APPIMAGE="$OUT_DIR/EVWLite-${VERSION}-x86_64.AppImage"
ARCH=x86_64 "$APPIMAGETOOL" --no-appstream "$APPDIR" "$OUT_APPIMAGE"
chmod +x "$OUT_APPIMAGE"

echo "AppImage générée : $OUT_APPIMAGE"
