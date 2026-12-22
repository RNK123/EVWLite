#!/usr/bin/env bash
set -euo pipefail

escape_log_output() {
  # Decode UTF-8 before escaping controls so printable Unicode stays readable.
  perl -MEncode -ne '
    my $line = decode("UTF-8", $_);
    $line =~ s/([\x00-\x09\x0b-\x1f\x7f-\x9f])/sprintf("\\x%02x", ord($1))/ge;
    print encode("UTF-8", $line);
  '
}

echo "=== EVWLite Desktop diagnostics ==="
LOG="${XDG_DATA_HOME:-$HOME/.local/share}/EVWLite/EVWLite/diagnostics.log"
ALT_LOG="${XDG_DATA_HOME:-$HOME/.local/share}/EVWLite/diagnostics.log"
if [[ -f "$LOG" ]]; then
  tail -n 50 "$LOG" | escape_log_output
elif [[ -f "$ALT_LOG" ]]; then
  tail -n 50 "$ALT_LOG" | escape_log_output
else
  echo "Aucun log desktop ($LOG)."
fi

if command -v adb >/dev/null 2>&1 && adb get-state >/dev/null 2>&1; then
  echo ""
  echo "=== EVWLite Android diagnostics (adb) ==="
  adb shell "run-as com.evwlite.app tail -n 50 files/diagnostics.log" 2>/dev/null | escape_log_output || \
    adb logcat -d -v time | grep -ai "evwlite" | tail -n 40 | escape_log_output || echo "Aucun log Android."
fi
