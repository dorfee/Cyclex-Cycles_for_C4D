#!/bin/bash
# Double-click in Finder: builds the macOS worker and plugin (Cinema 4D must be closed).
cd "$(dirname "$0")" || exit 1
if pgrep -f "Cinema 4D.app/Contents/MacOS" >/dev/null; then
  echo "Cinema 4D is running. Close it first, then double-click this file again."
else
  bash tools/build_worker_macos.sh && bash tools/build_plugin_macos.sh
  status=$?
  echo
  if [ "$status" -eq 0 ]; then echo "==> Worker and plugin built. You can start Cinema 4D."; else echo "==> Build failed (exit $status)."; fi
fi
echo
read -n 1 -s -r -p "Press any key to close this window."
