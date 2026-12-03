#!/bin/bash
# Double-click in Finder: full macOS build (dependencies, worker, plugin, dist/ package).
# Cinema 4D must be closed. Installation is separate: bash scripts/macos/install.sh
cd "$(dirname "$0")" || exit 1
if pgrep -f "Cinema 4D.app/Contents/MacOS" >/dev/null; then
  echo "Cinema 4D is running. Close it first, then double-click this file again."
else
  bash scripts/macos/build.sh all
  status=$?
  echo
  if [ "$status" -eq 0 ]; then echo "==> Build finished. Package is in dist/."; else echo "==> Build failed (exit $status)."; fi
fi
echo
read -n 1 -s -r -p "Press any key to close this window."
