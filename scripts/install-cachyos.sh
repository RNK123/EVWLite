#!/usr/bin/env bash
set -euo pipefail

REPO="${EVWLITE_REPO:-RNK123/EVWLite}"
VERSION="${EVWLITE_VERSION:-latest}"
DRY_RUN="${EVWLITE_DRY_RUN:-0}"

for cmd in sha256sum; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "Erreur : commande requise introuvable : $cmd" >&2
    exit 1
  fi
done

if [[ "$DRY_RUN" != "1" ]] && ! command -v pacman >/dev/null 2>&1; then
  echo "Erreur : pacman introuvable (ce script est prévu pour CachyOS / Arch Linux)." >&2
  exit 1
fi

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

PKG_NAME=""

if command -v gh >/dev/null 2>&1 && gh auth status >/dev/null 2>&1; then
  echo "→ Téléchargement de la release EVWLite (${VERSION}) via GitHub CLI..."
  GH_ARGS=(-R "$REPO" --dir "$TMP_DIR" --pattern '*cachyos-*.pkg.tar.zst' --pattern 'SHA256SUMS.txt')
  if [[ "$VERSION" == "latest" ]]; then
    gh release download "${GH_ARGS[@]}"
  else
    gh release download "v${VERSION#v}" "${GH_ARGS[@]}"
  fi
  PKG_FILE="$(find "$TMP_DIR" -maxdepth 1 -type f -name '*cachyos-*.pkg.tar.zst' | head -n 1 || true)"
  if [[ -z "$PKG_FILE" ]]; then
    echo "Erreur : aucun paquet CachyOS (.pkg.tar.zst) trouvé dans la release." >&2
    exit 1
  fi
  PKG_NAME="$(basename "$PKG_FILE")"
else
  if ! command -v curl >/dev/null 2>&1; then
    echo "Erreur : installez curl ou gh (GitHub CLI)." >&2
    exit 1
  fi

  TOKEN="${GITHUB_TOKEN:-${GH_TOKEN:-}}"
  CURL_AUTH=()
  if [[ -n "$TOKEN" ]]; then
    CURL_AUTH=(-H "Authorization: Bearer $TOKEN")
  fi

  if [[ "$VERSION" == "latest" ]]; then
    API_URL="https://api.github.com/repos/${REPO}/releases/latest"
  else
    API_URL="https://api.github.com/repos/${REPO}/releases/tags/v${VERSION#v}"
  fi

  echo "→ Recherche de la release EVWLite (${VERSION})..."
  if ! RELEASE_JSON="$(curl -fsSL -H 'Accept: application/vnd.github+json' "${CURL_AUTH[@]}" "$API_URL")"; then
    echo "Erreur : impossible de récupérer la release (si le dépôt est privé, connectez-vous avec 'gh auth login' ou définissez GITHUB_TOKEN)." >&2
    exit 1
  fi

  if ! command -v python3 >/dev/null 2>&1; then
    echo "Erreur : commande requise introuvable : python3" >&2
    exit 1
  fi

  PARSED_ASSETS="$(printf '%s' "$RELEASE_JSON" | python3 -c '
import json, sys, urllib.parse

def is_trusted(url: str) -> bool:
    try:
        p = urllib.parse.urlparse(url)
    except Exception:
        return False
    if p.scheme.lower() != "https" or not p.hostname:
        return False
    h = p.hostname.lower()
    return h == "github.com" or h.endswith(".githubusercontent.com")

def is_safe_name(name: str) -> bool:
    if not name or name in (".", ".."):
        return False
    return "/" not in name and "\\" not in name and ".." not in name and "\x00" not in name

try:
    data = json.load(sys.stdin)
except Exception:
    sys.exit(0)

pkg_name = ""
pkg_url = ""
sums_url = ""
for asset in data.get("assets", []):
    name = (asset.get("name") or "").strip()
    url = (asset.get("browser_download_url") or "").strip()
    if not is_safe_name(name) or not is_trusted(url):
        continue
    if not pkg_url and "cachyos-" in name and name.endswith(".pkg.tar.zst"):
        pkg_name = name
        pkg_url = url
    elif not sums_url and name.lower() == "sha256sums.txt":
        sums_url = url

print(f"{pkg_name}\t{pkg_url}\t{sums_url}")
')"

  IFS=$'\t' read -r PKG_NAME PKG_URL SUMS_URL <<< "$PARSED_ASSETS"

  if [[ -z "$PKG_URL" || -z "$PKG_NAME" ]]; then
    echo "Erreur : aucun paquet CachyOS (.pkg.tar.zst) fiable trouvé dans la release." >&2
    exit 1
  fi
  if [[ -z "$SUMS_URL" ]]; then
    echo "Erreur : SHA256SUMS.txt manquant ou non fiable dans la release (vérification obligatoire)." >&2
    exit 1
  fi

  echo "→ Téléchargement de ${PKG_NAME}..."
  curl -fL --progress-bar "${CURL_AUTH[@]}" "$PKG_URL" -o "$TMP_DIR/$PKG_NAME"
  curl -fsSL "${CURL_AUTH[@]}" "$SUMS_URL" -o "$TMP_DIR/SHA256SUMS.txt"
fi

if [[ ! -f "$TMP_DIR/SHA256SUMS.txt" ]]; then
  echo "Erreur : SHA256SUMS.txt manquant (vérification obligatoire)." >&2
  exit 1
fi

echo "→ Vérification de l'empreinte SHA-256..."
EXPECTED_LINE="$(awk -v pkg="$PKG_NAME" '
  BEGIN { found = 0 }
  {
    line = $0
    sub(/\r$/, "", line)
    if (line == "" || substr(line, 1, 1) == "#") next
    if (length(line) > 66 && substr(line, 65, 1) == " ") {
      hash = tolower(substr(line, 1, 64))
      if (hash !~ /^[0-9a-f]{64}$/) next
      rest = substr(line, 65)
      sub(/^ +/, "", rest)
      if (substr(rest, 1, 1) == "*") rest = substr(rest, 2)
      if (rest == pkg) {
        print hash "  " pkg
        found = 1
        exit 0
      }
    }
  }
  END { if (!found) exit 1 }
' "$TMP_DIR/SHA256SUMS.txt" || true)"
if [[ -z "$EXPECTED_LINE" ]]; then
  echo "Erreur : ${PKG_NAME} introuvable dans SHA256SUMS.txt." >&2
  exit 1
fi
(cd "$TMP_DIR" && printf '%s\n' "$EXPECTED_LINE" | sha256sum -c - >/dev/null)
echo "  SHA-256 OK."

if [[ "$DRY_RUN" == "1" ]]; then
  echo "Dry-run terminé : $TMP_DIR/$PKG_NAME vérifié."
  exit 0
fi

echo "→ Installation via pacman..."
if [[ "$EUID" -eq 0 ]]; then
  pacman -U --noconfirm "$TMP_DIR/$PKG_NAME"
elif command -v sudo >/dev/null 2>&1; then
  sudo pacman -U --noconfirm "$TMP_DIR/$PKG_NAME"
elif command -v doas >/dev/null 2>&1; then
  doas pacman -U --noconfirm "$TMP_DIR/$PKG_NAME"
else
  echo "Erreur : exécutez en root ou installez sudo/doas." >&2
  exit 1
fi

echo "✓ EVWLite est installé ! Lancez-le depuis votre menu d'applications ou avec : evwlite"
