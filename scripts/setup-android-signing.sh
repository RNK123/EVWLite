#!/usr/bin/env bash
set -euo pipefail

# Generates a persistent Android release keystore outside the repository
# and uploads the 4 signing secrets to GitHub Actions via `gh secret set`
# so Android in-app updates always share the same signing certificate.

KEYSTORE_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/evwlite"
KEYSTORE_PATH="${1:-$KEYSTORE_DIR/android-release.keystore}"
KEY_ALIAS="${ANDROID_KEY_ALIAS:-evwlite}"

if ! command -v keytool >/dev/null 2>&1; then
  if [[ -x "/home/eren/.gemini/antigravity/scratch/.toolchain/jdk-21/bin/keytool" ]]; then
    export PATH="/home/eren/.gemini/antigravity/scratch/.toolchain/jdk-21/bin:$PATH"
  else
    echo "Error: keytool not found. Install JDK 21 or add keytool to PATH." >&2
    exit 1
  fi
fi

if ! command -v gh >/dev/null 2>&1; then
  echo "Error: GitHub CLI (gh) not found." >&2
  exit 1
fi

mkdir -p "$(dirname "$KEYSTORE_PATH")"
chmod 700 "$(dirname "$KEYSTORE_PATH")"

if [[ -f "$KEYSTORE_PATH" ]]; then
  echo "Using existing keystore: $KEYSTORE_PATH"
  read -r -s -p "Keystore password: " STORE_PASS
  echo
  read -r -s -p "Key password (Enter if same): " KEY_PASS
  echo
  KEY_PASS="${KEY_PASS:-$STORE_PASS}"
else
  STORE_PASS="$(openssl rand -base64 24 | tr -dc 'A-Za-z0-9' | head -c 24)"
  KEY_PASS="$STORE_PASS"
  STORE_PASS="$STORE_PASS" KEY_PASS="$KEY_PASS" keytool -genkeypair -v \
    -keystore "$KEYSTORE_PATH" \
    -storetype PKCS12 \
    -alias "$KEY_ALIAS" \
    -keyalg RSA \
    -keysize 4096 \
    -validity 10000 \
    -storepass:env STORE_PASS \
    -keypass:env KEY_PASS \
    -dname "CN=EVWLite, OU=Mobile, O=EVWLite, L=Local, ST=Local, C=FR"
  chmod 600 "$KEYSTORE_PATH"
  echo "Created keystore: $KEYSTORE_PATH (keep a safe backup of this file!)"
fi

base64 -w0 "$KEYSTORE_PATH" | gh secret set ANDROID_KEYSTORE_BASE64
printf '%s' "$STORE_PASS" | gh secret set ANDROID_KEYSTORE_PASSWORD
printf '%s' "$KEY_ALIAS" | gh secret set ANDROID_KEY_ALIAS
printf '%s' "$KEY_PASS" | gh secret set ANDROID_KEY_PASSWORD

ENV_FILE="$KEYSTORE_DIR/android-signing.env"
umask 077
{
  printf 'ANDROID_KEYSTORE_PATH=%q\n' "$KEYSTORE_PATH"
  printf 'ANDROID_KEYSTORE_PASSWORD=%q\n' "$STORE_PASS"
  printf 'ANDROID_KEY_ALIAS=%q\n' "$KEY_ALIAS"
  printf 'ANDROID_KEY_PASSWORD=%q\n' "$KEY_PASS"
} > "$ENV_FILE"
chmod 600 "$ENV_FILE"

echo "Configured GitHub Actions secrets: ANDROID_KEYSTORE_BASE64, ANDROID_KEYSTORE_PASSWORD, ANDROID_KEY_ALIAS, ANDROID_KEY_PASSWORD."
echo "Saved local signing env (chmod 600): $ENV_FILE"
