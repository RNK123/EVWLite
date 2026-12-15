#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="${1:-${EVWLITE_VERSION:-1.0.0}}"
VERSION="${VERSION#v}"
# Arch PKGBUILD pkgver cannot contain hyphens.
PKGVER="${VERSION//-/_}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/dist}"
MARCH="${EVWLITE_MARCH:-x86-64-v3}"
TUNE="${EVWLITE_TUNE:-generic}"
JOBS="${EVWLITE_JOBS:-4}"

WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT

mkdir -p "$OUT_DIR"

# Archive the current checkout directly so CI and local builds do not depend on a published tag tarball.
tar -C "$ROOT_DIR" \
  --exclude='./.git' \
  --exclude='./dist' \
  --exclude='./android' \
  --exclude='./desktop/build' \
  --exclude='./desktop/build-*' \
  --transform="s|^\.|EVWLite-${PKGVER}|" \
  -czf "$WORK_DIR/evwlite-${PKGVER}.tar.gz" .

sed "s|^pkgver=.*|pkgver=${PKGVER}|" "$ROOT_DIR/desktop/packaging/PKGBUILD" > "$WORK_DIR/PKGBUILD"

(
  cd "$WORK_DIR"
  EVWLITE_DISPLAY_VERSION="$VERSION" \
  EVWLITE_MARCH="$MARCH" \
  EVWLITE_TUNE="$TUNE" \
  EVWLITE_JOBS="$JOBS" \
  makepkg -f --noconfirm --skipchecksums
)

PKG_FILE="$(find "$WORK_DIR" -maxdepth 1 -type f -name 'evwlite-*.pkg.tar.*' ! -name '*-debug-*' | head -n 1)"
if [[ -z "$PKG_FILE" ]]; then
  echo "Erreur: aucun paquet .pkg.tar.* généré par makepkg" >&2
  exit 1
fi

EXT="${PKG_FILE##*.pkg.tar.}"
ARCH_TAG="x86_64_v3"
if [[ "$MARCH" == "x86-64" ]]; then
  ARCH_TAG="x86_64"
fi
DEST="$OUT_DIR/EVWLite-${VERSION}-cachyos-${ARCH_TAG}.pkg.tar.${EXT}"
cp -f "$PKG_FILE" "$DEST"
cp -f "$WORK_DIR/PKGBUILD" "$OUT_DIR/PKGBUILD"

echo "Paquet CachyOS généré : $DEST"
