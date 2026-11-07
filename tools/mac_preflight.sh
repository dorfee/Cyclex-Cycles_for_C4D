#!/bin/bash
# B2.0 read-only Mac preflight for the Cyclex macOS port.
# Collects host/toolchain/dependency facts. It never installs, builds, downloads,
# launches Cinema 4D or changes repository/submodule state.
# Usage (from the repository root, in macOS Terminal):  bash tools/mac_preflight.sh
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT_DIR="$ROOT/local/preflight"
mkdir -p "$OUT_DIR"
OUT="$OUT_DIR/mac-preflight-$(date -u +%Y%m%d-%H%M%S).txt"

section() { printf '\n## %s\n' "$1"; }
run() { printf '$ %s\n' "$*"; "$@" 2>&1 || printf '(exit %s)\n' "$?"; }
have() { command -v "$1" >/dev/null 2>&1; }

{
echo "# Cyclex macOS preflight (B2.0, read-only)"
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
for t in cmake python python3 git git-lfs ninja brew; do
  if have "$t"; then printf '%-8s %s\n' "$t" "$(command -v "$t")"; else printf '%-8s not found\n' "$t"; fi
done
have cmake   && run cmake --version
have python  && run python --version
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
echo "-- SDK archives / folders"
ls -d /Applications/Maxon*Cinema*4D*/sdk* /Applications/Maxon*/sdk* "$HOME"/Dev/*sdk* "$HOME"/Dev/*SDK* 2>/dev/null || echo "(no sdk found in common places)"

section "Repository state"
cd "$ROOT"
run git rev-parse --abbrev-ref HEAD
run git rev-parse HEAD
run git status --short --ignore-submodules=dirty
run git submodule status
echo "-- pinned Cycles expected a456b761034dda42c32eef9f4aae0fa5a5c9f604"
if [ -d third_party/cycles ]; then
  ( cd third_party/cycles
    run git rev-parse HEAD
    echo "-- lib/macos_arm64 gitlink expected 5a140a8ccc8c070221b1b06e2c6f89f136c5758d"
    run git ls-tree HEAD lib/macos_arm64
    run git -C lib/macos_arm64 rev-parse HEAD
    du -sh lib/macos_arm64 2>/dev/null || echo "lib/macos_arm64: missing"
    ls lib/macos_arm64 2>/dev/null | head -40 )
fi
echo
echo "# end"
} > "$OUT" 2>&1

echo "Preflight written to: $OUT"
