#!/bin/bash
# Installs the latest macOS package into the user plugins folder of Cinema 4D (B2.3 prep).
# Layout (flat, as on Windows):  plugins/Cyclex/{Cyclex.xlib,res/,worker/{cinecycles_worker,lib/,source/}}
# RenderView finds worker/ beside the plugin without cinecycles.ini.
# Safety: refuses while Cinema runs; moves an existing plugins/Cyclex into build/backups/;
# never touches prefs files, other plugins or the Cinema application.
# Usage: bash tools/install_macos.sh [2026|2027] [package-dir]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="${1:-2026}"
PACKAGE="${2:-$(ls -d "$ROOT"/build/manual-macos/*/Cyclex 2>/dev/null | sort | tail -1)}"
WORKER="$ROOT/build/cycles-install-macos"
STAMP="$(date -u +%Y%m%d-%H%M%S)"

[ -n "$PACKAGE" ] && [ -f "$PACKAGE/Cyclex.xlib" ] && [ -d "$PACKAGE/res" ] || { echo "No plugin package (run build_plugin_macos.sh)"; exit 1; }
[ -x "$WORKER/cinecycles_worker" ] && [ -d "$WORKER/lib" ] || { echo "No worker (run build_worker_macos.sh)"; exit 1; }
if pgrep -f "Maxon Cinema 4D $VERSION/Cinema 4D.app" >/dev/null; then echo "Close Cinema 4D $VERSION first."; exit 1; fi

PREFS=()
while IFS= read -r line; do PREFS+=("$line"); done < <(ls -d "$HOME/Library/Preferences/Maxon/Maxon Cinema 4D ${VERSION}"_* 2>/dev/null | grep -v -i 'team\|server\|client\|commandline\|cineware' || true)
[ "${#PREFS[@]}" -eq 1 ] || { echo "Expected one Cinema 4D $VERSION preferences folder, found ${#PREFS[@]}:"; printf '  %s\n' "${PREFS[@]}"; echo "Start Cinema once (creates it) or pass the right one."; exit 1; }
PLUGINS="${PREFS[0]}/plugins"
TARGET="$PLUGINS/Cyclex"
mkdir -p "$PLUGINS"

if [ -e "$TARGET" ]; then
  BACKUP="$ROOT/build/backups/macos-$STAMP-before-install"
  mkdir -p "$BACKUP"
  mv "$TARGET" "$BACKUP/Cyclex"
  echo "==> Previous plugins/Cyclex moved to $BACKUP/Cyclex"
fi
STAGE="$PLUGINS/.Cyclex-install-$STAMP"
mkdir -p "$STAGE/worker"
cp "$PACKAGE/Cyclex.xlib" "$STAGE/Cyclex.xlib"
rsync -a --exclude '.DS_Store' "$PACKAGE/res/" "$STAGE/res/"
rsync -a --exclude '.DS_Store' "$WORKER/" "$STAGE/worker/"
mv "$STAGE" "$TARGET"   # appears complete or not at all
xattr -dr com.apple.quarantine "$TARGET" 2>/dev/null || true

{
  echo "installed=$STAMP target=$TARGET"
  echo "repo=$(git -C "$ROOT" rev-parse HEAD)"
  shasum -a 256 "$TARGET/Cyclex.xlib" "$TARGET/worker/cinecycles_worker"
} | tee "$ROOT/build/logs/macos-install-$STAMP.txt"
echo "INSTALLED into Cinema 4D $VERSION: $TARGET (not started)."
