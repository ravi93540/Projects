#!/usr/bin/env bash
# Live microphone detection on macOS and Linux. Needs ffmpeg.
set -euo pipefail
BIN="${1:-build/siren_detect}"
case "$(uname -s)" in
  Darwin) INPUT=(-f avfoundation -i ":0") ;;                 # default mic; list with: ffmpeg -f avfoundation -list_devices true -i ""
  Linux)  if command -v pactl >/dev/null 2>&1; then INPUT=(-f pulse -i default); else INPUT=(-f alsa -i default); fi ;;
  *) echo "unsupported OS" >&2; exit 1 ;;
esac
echo "Listening... play a siren near the mic (Ctrl-C to stop)" >&2
ffmpeg -hide_banner -loglevel error "${INPUT[@]}" -ac 1 -ar 16000 -f s16le - | "$BIN" --stdin
