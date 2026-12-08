#!/usr/bin/env bash
set -euo pipefail
echo "=== EVWLite Desktop diagnostics ==="
LOG="${XDG_DATA_HOME:-$HOME/.local/share}/EVWLite/EVWLite/diagnostics.log"
ALT_LOG="${XDG_DATA_HOME:-$HOME/.local/share}/EVWLite/diagnostics.log"
if [[ -f "$LOG" ]]; then
  tail -n 50 "$LOG"
elif [[ -f "$ALT_LOG" ]]; then
  tail -n 50 "$ALT_LOG"
else
  echo "Aucun log desktop ($LOG)."
fi

if command -v adb >/dev/null 2>&1 && adb get-state >/dev/null 2>&1; then
  echo ""
  echo "=== EVWLite Android diagnostics (adb) ==="
  adb shell "run-as com.evwlite.app tail -n 50 files/diagnostics.log" 2>/dev/null || \
    adb logcat -d -v time | grep -i "evwlite" | tail -n 40 || echo "Aucun log Android."
fi
