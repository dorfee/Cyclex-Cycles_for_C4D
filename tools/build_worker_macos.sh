#!/bin/bash
# macOS arm64 counterpart of tools/build_cycles.ps1 + tools/build_worker.ps1 (B2.2 CPU, B2.4 Metal, B2.5 OIDN).
# Configures the pinned official Cycles with Blender's precompiled lib/macos_arm64 and the
# unmodified upstream CMake, adds cinecycles_worker through worker/cmake-hook.cmake and
# installs both into build/cycles-install-macos. Never touches Cinema, prefs or plugins.
# Usage (macOS Terminal, repository root):  bash tools/build_worker_macos.sh [jobs]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SOURCE="$ROOT/third_party/cycles"
BUILD="$ROOT/build/cycles-macos"
INSTALL="$ROOT/build/cycles-install-macos"
LOGS="$ROOT/build/logs"
STAMP="$(date -u +%Y%m%d-%H%M%S)"
LOG="$LOGS/macos-worker-$STAMP.log"
JOBS="${1:-$(sysctl -n hw.ncpu)}"
mkdir -p "$LOGS"

expect_rev() { # path expected
  local actual
  actual="$(git -C "$1" rev-parse HEAD)"
  if [ "$actual" != "$2" ]; then echo "Unexpected revision in $1: $actual (expected $2)"; exit 1; fi
}
[ "$(uname -s)" = "Darwin" ] && [ "$(uname -m)" = "arm64" ] || { echo "Run on Apple Silicon macOS"; exit 1; }
xcodebuild -version >/dev/null || { echo "Xcode is not selected (xcode-select -s ...)"; exit 1; }
expect_rev "$SOURCE" a456b761034dda42c32eef9f4aae0fa5a5c9f604
expect_rev "$SOURCE/lib/macos_arm64" 5a140a8ccc8c070221b1b06e2c6f89f136c5758d


source "$ROOT/tools/macos_progress.sh"

# Metal + OpenImageDenoise are the macOS backends Blender ships (B2.4/B2.5); OIDN comes
# from the same precompiled lib/macos_arm64 and is bundled by upstream install.
FEATURES_ON=(DEVICE_METAL OPENIMAGEDENOISE)
FEATURES_OFF=(ALEMBIC EMBREE OPENSUBDIV OPENVDB NANOVDB OSL USD HYDRA_RENDER_DELEGATE
  DEVICE_CUDA DEVICE_OPTIX DEVICE_HIP DEVICE_ONEAPI STANDALONE_GUI)
CONFIGURE=(-S "$SOURCE" -B "$BUILD" -G "Unix Makefiles"
  -DCMAKE_BUILD_TYPE=Release
  -DCMAKE_OSX_ARCHITECTURES=arm64
  -DCMAKE_INSTALL_PREFIX="$INSTALL"
  -DCMAKE_PROJECT_Cycles_INCLUDE="$ROOT/worker/cmake-hook.cmake"
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5
  -DWITH_CYCLES_NATIVE_ONLY=ON
  -DWITH_STRICT_BUILD_OPTIONS=ON
  -DBUILD_TESTING=OFF)
for feature in "${FEATURES_ON[@]}"; do CONFIGURE+=("-DWITH_CYCLES_$feature=ON"); done
for feature in "${FEATURES_OFF[@]}"; do CONFIGURE+=("-DWITH_CYCLES_$feature=OFF"); done

{
  echo "# Cyclex macOS worker build $STAMP"
  echo "# repo $(git -C "$ROOT" rev-parse HEAD) branch $(git -C "$ROOT" rev-parse --abbrev-ref HEAD)"
  git -C "$ROOT" status --short --ignore-submodules=dirty
  cmake --version | head -1
  xcodebuild -version
} >"$LOG" 2>&1

echo "==> Log: $LOG"
cmake "${CONFIGURE[@]}" >>"$LOG" 2>&1 &
CONFIGURE_PID=$!
spinner "Configuring Cycles" "$CONFIGURE_PID"
if ! wait "$CONFIGURE_PID"; then tail -45 "$LOG"; echo "CONFIGURE FAILED"; exit 1; fi
echo "==> Configured Cycles ($((SECONDS))s)"
set +e
cmake --build "$BUILD" --config Release --target install --parallel "$JOBS" 2>&1 | progress_bar "Building ($JOBS jobs)"
BUILD_STATUS=${PIPESTATUS[0]}
set -e
if [ "$BUILD_STATUS" -ne 0 ]; then
  echo "==> Errors:"
  grep -E 'error:|undefined symbol|ld: ' "$LOG" | sort -u | head -40; echo "BUILD FAILED (full log: $LOG)"; exit 1
fi
echo "==> Built and installed into $INSTALL ($((SECONDS))s total)"
WORKER="$INSTALL/cinecycles_worker"
[ -x "$WORKER" ] || { echo "Worker missing after install: $WORKER"; exit 1; }
{ echo "# result"; file "$WORKER"; shasum -a 256 "$WORKER"; otool -L "$WORKER"; } >>"$LOG" 2>&1
file "$WORKER"
shasum -a 256 "$WORKER"
echo "BUILT macOS worker (CPU + Metal, OIDN): $WORKER — not installed into Cinema, not run."
