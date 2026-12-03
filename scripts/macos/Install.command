#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Cyclex installer for macOS, shipped in every package next to the Cyclex folder.
# Double-click in Finder. Copies Cyclex/ into the plugins folder of Cinema 4D 2026/2027
# (user preferences), removes the download quarantine from the copied files and nothing else.
# An existing plugins/Cyclex is moved next to the plugins folder (Cyclex-backup-<date>).
# Never changes preferences, other plugins or the Cinema 4D application.
cd "$(dirname "$0")" || exit 1
SOURCE="$PWD/Cyclex"
finish() { echo; read -n 1 -s -r -p "Press any key to close this window."; echo; exit "$1"; }

if [ "$(uname -m)" != "arm64" ]; then
  echo "Cyclex for macOS runs only on Apple Silicon (M1 or newer). This Mac is $(uname -m)."; finish 1
fi
if [ ! -f "$SOURCE/Cyclex.xlib" ] || [ ! -d "$SOURCE/res" ] || [ ! -f "$SOURCE/worker/cyclex_worker" ]; then
  echo "The Cyclex folder is missing or incomplete next to this file. Unpack the whole archive again."; finish 1
fi

FOLDERS=()
while IFS= read -r line; do FOLDERS+=("$line"); done < <(
  ls -d "$HOME/Library/Preferences/Maxon/Maxon Cinema 4D 2026"_* "$HOME/Library/Preferences/Maxon/Maxon Cinema 4D 2027"_* 2>/dev/null |
  grep -v -i 'team\|server\|client\|commandline\|cineware' || true)
if [ "${#FOLDERS[@]}" -eq 0 ]; then
  echo "No Cinema 4D 2026/2027 preferences folder found. Start Cinema 4D once, close it, run this again."; finish 1
fi
PREFS="${FOLDERS[0]}"
if [ "${#FOLDERS[@]}" -gt 1 ]; then
  echo "Several Cinema 4D installations found:"
  for i in "${!FOLDERS[@]}"; do echo "  $((i + 1))) $(basename "${FOLDERS[$i]}")"; done
  read -r -p "Install into which one (number): " choice
  [[ "$choice" =~ ^[0-9]+$ ]] && [ "$choice" -ge 1 ] && [ "$choice" -le "${#FOLDERS[@]}" ] || { echo "Cancelled."; finish 1; }
  PREFS="${FOLDERS[$((choice - 1))]}"
fi

while pgrep -f "Cinema 4D.app/Contents/MacOS" >/dev/null; do
  read -r -p "Cinema 4D is running. Close it, then press Return (or type q to cancel): " answer
  [ "$answer" = "q" ] && { echo "Cancelled."; finish 1; }
done

PLUGINS="$PREFS/plugins"
TARGET="$PLUGINS/Cyclex"
STAMP="$(date +%Y%m%d-%H%M%S)"
mkdir -p "$PLUGINS" || finish 1
if [ -e "$TARGET" ]; then
  BACKUP="$PREFS/Cyclex-backup-$STAMP"   # outside plugins/, so Cinema never loads two copies
  mv "$TARGET" "$BACKUP" || finish 1
  echo "Previous Cyclex moved to: $BACKUP"
fi
STAGE="$PLUGINS/.Cyclex-install-$STAMP"
ditto "$SOURCE" "$STAGE" || { echo "Copy failed."; finish 1; }
mv "$STAGE" "$TARGET" || finish 1   # appears complete or not at all
# Files downloaded from the internet are quarantined; the unsigned worker would be blocked.
xattr -dr com.apple.quarantine "$TARGET" 2>/dev/null || true
echo
echo "Cyclex installed: $TARGET"
echo "Start Cinema 4D and choose Cyclex in Render Settings."
finish 0
