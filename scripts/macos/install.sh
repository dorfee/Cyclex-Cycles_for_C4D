#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Installs a macOS package into the user plugins folder of Cinema 4D.
# Developer install from this repository; other Macs use Install.command inside the package.
# Layout (flat, as on Windows):  plugins/Cyclex/{Cyclex.xlib,res/,worker/{cyclex_worker,lib/,source/}}
# The plugin finds worker/ beside itself.
# Safety: refuses while Cinema runs; moves an existing plugins/Cyclex into build/backups/;
# never touches prefs files, other plugins or the Cinema application.
# Usage: bash scripts/macos/install.sh [2026|2027] [package.zip|package-dir]   (default: newest dist/Cyclex-macos-*/, else newest .zip)
set -euo pipefail
source "$(dirname "$0")/common.sh"
VERSION="${1:-2026}"
STAMP="$(date -u +%Y%m%d-%H%M%S)"
# Default: the unpacked newest package in dist/; without one, the newest .zip there.
PACKAGE="${2:-$( { ls -d "$DIST"/Cyclex-macos-*/ 2>/dev/null || true; } | sort | tail -1)}"
[ -n "$PACKAGE" ] || PACKAGE="$( { ls -d "$DIST"/Cyclex-macos-*.zip 2>/dev/null || true; } | sort | tail -1)"
PACKAGE="${PACKAGE%/}"
# A .zip is unpacked into build/ first.
if [ -f "$PACKAGE" ] && [ "${PACKAGE##*.}" = "zip" ]; then
  UNPACKED="$BUILD/install-unpacked-$STAMP"
  mkdir -p "$UNPACKED"
  ditto -x -k "$PACKAGE" "$UNPACKED"
  PACKAGE="$( { ls -d "$UNPACKED"/Cyclex-macos-*/ 2>/dev/null || true; } | head -1)"
  PACKAGE="${PACKAGE%/}"
fi
# Packages contain the plugin folder as Cyclex/ (older packages were flat).
[ -n "$PACKAGE" ] && [ -d "$PACKAGE/Cyclex" ] && PACKAGE="$PACKAGE/Cyclex"

[ -n "$PACKAGE" ] && [ -f "$PACKAGE/Cyclex.xlib" ] && [ -d "$PACKAGE/res" ] && [ -x "$PACKAGE/worker/cyclex_worker" ] ||
  { echo "No complete package in dist/ (run: bash scripts/macos/build.sh all)"; exit 1; }
if pgrep -f "Maxon Cinema 4D $VERSION/Cinema 4D.app" >/dev/null; then echo "Close Cinema 4D $VERSION first."; exit 1; fi

PREFS=()
while IFS= read -r line; do PREFS+=("$line"); done < <(ls -d "$HOME/Library/Preferences/Maxon/Maxon Cinema 4D ${VERSION}"_* 2>/dev/null |
  grep -v -i 'team\|server\|client\|commandline\|cineware' || true)
[ "${#PREFS[@]}" -eq 1 ] || { echo "Expected one Cinema 4D $VERSION preferences folder, found ${#PREFS[@]}:"; printf '  %s\n' "${PREFS[@]}";
  echo "Start Cinema once (creates it)."; exit 1; }
PLUGINS="${PREFS[0]}/plugins"
TARGET="$PLUGINS/Cyclex"
mkdir -p "$PLUGINS" "$LOGS"

if [ -e "$TARGET" ]; then
  BACKUP="$BUILD/backups/macos-$STAMP-before-install"
  mkdir -p "$BACKUP"
  mv "$TARGET" "$BACKUP/Cyclex"
  echo "==> Previous plugins/Cyclex moved to $BACKUP/Cyclex"
fi
STAGE="$PLUGINS/.Cyclex-install-$STAMP"
mkdir -p "$STAGE"
rsync -a --exclude '.DS_Store' "$PACKAGE/" "$STAGE/"   # VERSION.txt stays: About Cyclex reads it
mv "$STAGE" "$TARGET"   # appears complete or not at all
xattr -dr com.apple.quarantine "$TARGET" 2>/dev/null || true

{
  echo "installed=$STAMP target=$TARGET package=$PACKAGE"
  shasum -a 256 "$TARGET/Cyclex.xlib" "$TARGET/worker/cyclex_worker"
} | tee "$LOGS/macos-install-$STAMP.txt"
echo "INSTALLED into Cinema 4D $VERSION: $TARGET (not started)."
