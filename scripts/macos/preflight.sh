#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Read-only Mac preflight (B2.0): host, toolchain, Cinema 4D and dependency facts.
# Never installs, builds, downloads, launches Cinema 4D or changes repository/deps state.
# Usage (Terminal, repository root):  bash scripts/macos/preflight.sh
set -u
source "$(dirname "$0")/common.sh"
load_env
OUT_DIR="$BUILD/preflight"
mkdir -p "$OUT_DIR"
OUT="$OUT_DIR/mac-preflight-$(date -u +%Y%m%d-%H%M%S).txt"

section() { printf '\n## %s\n' "$1"; }
run() { printf '$ %s\n' "$*"; "$@" 2>&1 || printf '(exit %s)\n' "$?"; }
have() { command -v "$1" >/dev/null 2>&1; }

{
echo "# Cyclex macOS preflight (read-only)"
echo "UTC: $(date -u '+%Y-%m-%d %H:%M:%S')"
echo "Repository: $ROOT"

section "Machine"
run sw_vers
run uname -m
run sysctl -n machdep.cpu.brand_string
run sysctl -n hw.memsize
run sysctl -n hw.perflevel0.physicalcpu hw.perflevel1.physicalcpu
system_profiler SPDisplaysDataType 2>/dev/null | grep -E 'Chipset Model|Metal|Total Number of Cores' || echo "(no display/Metal info)"

section "Disk (repository volume)"
run df -h "$ROOT"
case "$ROOT" in
  *"Mobile Documents"*|*iCloud*|*Yandex.Disk*|*Dropbox*|*OneDrive*) echo "WARNING: repository is inside a cloud-synced folder";;
  *) echo "Repository is outside known cloud-sync folders";;
esac

section "Xcode / SDK / Metal"
run xcode-select -p
have xcodebuild && run xcodebuild -version || echo "xcodebuild: not found"
have xcrun && { run xcrun --show-sdk-version; run xcrun --show-sdk-path; run xcrun -f metal; run xcrun -f metallib; run xcrun clang --version; } || echo "xcrun: not found"

section "Build tools"
for t in cmake python python3 git git-lfs ninja brew rsync; do
  if have "$t"; then printf '%-8s %s\n' "$t" "$(command -v "$t")"; else printf '%-8s not found\n' "$t"; fi
done
have cmake   && run cmake --version
have python3 && run python3 --version
have git     && run git --version
git lfs version 2>&1 || echo "git lfs: not available"

section "Cinema 4D installations"
ls -d /Applications/Maxon*Cinema*4D* /Applications/Maxon*/Cinema*4D* 2>/dev/null || echo "(none under /Applications)"
for app in /Applications/Maxon*Cinema*4D*/Cinema\ 4D.app /Applications/Maxon*/Cinema\ 4D.app; do
  [ -d "$app" ] || continue
  echo "-- $app"
  /usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$app/Contents/Info.plist" 2>/dev/null
  lipo -archs "$app/Contents/MacOS/Cinema 4D" 2>/dev/null
done

section "Cinema 4D SDK"
echo "C4D_SDK_DIR=${C4D_SDK_DIR:-(not set)}"
if [ -n "${C4D_SDK_DIR:-}" ]; then
  grep -h 'MAXON_API_ABI_VERSION' "$C4D_SDK_DIR/frameworks/core.framework/source/maxon/apibase_version.h" 2>/dev/null || echo "(SDK ABI header not found)"
fi

section "Repository and dependencies"
repo_info
echo "-- Cycles expected $CYCLES_SHA"
git -C "$CYCLES_SOURCE" rev-parse HEAD 2>/dev/null || echo "deps/cycles-source: missing (bash scripts/macos/build.sh deps)"
echo "-- lib/macos_arm64 expected $MAC_LIBS_SHA"
git -C "$MAC_LIBS" rev-parse HEAD 2>/dev/null || echo "lib/macos_arm64: missing"
du -sh "$MAC_LIBS" 2>/dev/null
echo
echo "# end"
} > "$OUT" 2>&1

echo "Preflight written to: $OUT"
