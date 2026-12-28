#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Full macOS arm64 build of Cyclex (counterpart of scripts/build.ps1):
#   deps    pinned Cycles + Blender lib/macos_arm64 (Git LFS) into deps/
#   worker  official Cycles (CPU + Metal, OpenImageDenoise) + cyclex_worker via src/worker/cmake-hook.cmake
#   plugin  Maxon SDK 2026.3 CMake + Xcode, src/plugin as the only module
#   all     deps + worker + plugin + package dist/Cyclex-macos-<version>/
# Settings: C4D_SDK_DIR and JOBS from the environment or .env. Never installs or runs Cinema 4D.
# Usage (Terminal, repository root):  bash scripts/macos/build.sh [all|deps|worker|plugin]
set -euo pipefail
source "$(dirname "$0")/common.sh"
load_env
TARGET="${1:-all}"
JOBS="${JOBS:-$(sysctl -n hw.ncpu)}"
STAMP="$(date -u +%Y%m%d-%H%M%S)"
mkdir -p "$LOGS"
require_mac
acquire_build_lock

fetch_pinned() { # dir remote sha previous-sha
  local dir="$1" remote="$2" sha="$3" previous="$4"
  if [ ! -d "$dir/.git" ] && [ ! -f "$dir/.git" ]; then
    echo "==> Fetching $(basename "$dir") @ ${sha:0:10}"
    mkdir -p "$dir"
    git init --quiet "$dir"
    git -C "$dir" remote add origin "$remote"
    git -C "$dir" fetch --depth 1 origin "$sha"
    git -C "$dir" checkout --quiet --detach FETCH_HEAD
  fi
  if [ "$(git -C "$dir" rev-parse HEAD)" = "$previous" ]; then
    # numstat compares content, so LFS files already pulled do not count as changes.
    [ -z "$(git -C "$dir" diff --numstat --ignore-submodules=all HEAD)" ] ||
      { echo "Refusing to update $dir to $sha: it has local changes"; exit 1; }
    echo "==> Updating $(basename "$dir") ${previous:0:10} -> ${sha:0:10}"
    git -C "$dir" rev-parse --verify --quiet "$sha^{commit}" >/dev/null ||
      git -C "$dir" fetch --depth 1 "$remote" "$sha"
    git -C "$dir" checkout --quiet --force --detach "$sha"
  fi
  expect_rev "$dir" "$sha"
  echo "==> OK $(basename "$dir")"
}

stage_deps() {
  git lfs version >/dev/null 2>&1 || { echo "Git LFS not found (brew install git-lfs && git lfs install)."; exit 1; }
  mkdir -p "$DEPS"
  export GIT_LFS_SKIP_SMUDGE=1
  fetch_pinned "$CYCLES_SOURCE" "$CYCLES_REMOTE" "$CYCLES_SHA" "$CYCLES_SHA_PREVIOUS"
  fetch_pinned "$MAC_LIBS" "$MAC_LIBS_REMOTE" "$MAC_LIBS_SHA" "$MAC_LIBS_SHA_PREVIOUS"
  unset GIT_LFS_SKIP_SMUDGE
  echo "==> Pulling lib/macos_arm64 LFS files (large download on first run)"
  git -C "$MAC_LIBS" lfs pull
  echo "==> Dependencies ready in $DEPS"
}

stage_worker() {
  local LOG="$LOGS/macos-worker-$STAMP.log"
  expect_rev "$CYCLES_SOURCE" "$CYCLES_SHA"
  expect_rev "$MAC_LIBS" "$MAC_LIBS_SHA"
  # Build trees of another Cycles revision keep stale cache entries and libraries.
  local stamp="$WORKER_BUILD/cyclex-cycles-sha.txt"
  if [ "$(cat "$stamp" 2>/dev/null || true)" != "$CYCLES_SHA" ]; then
    rm -rf "$WORKER_BUILD" "$WORKER_INSTALL"
    mkdir -p "$WORKER_BUILD"
    printf '%s' "$CYCLES_SHA" >"$stamp"
  fi
  # Metal + OpenImageDenoise are the macOS backends Blender ships; OIDN comes from the same
  # precompiled lib/macos_arm64 and is bundled by the upstream install.
  local FEATURES_ON=(DEVICE_METAL OPENIMAGEDENOISE)
  local FEATURES_OFF=(ALEMBIC EMBREE OPENSUBDIV OPENVDB NANOVDB OSL USD HYDRA_RENDER_DELEGATE
    DEVICE_CUDA DEVICE_OPTIX DEVICE_HIP DEVICE_ONEAPI STANDALONE_GUI)
  local CONFIGURE=(-S "$CYCLES_SOURCE" -B "$WORKER_BUILD" -G "Unix Makefiles"
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_OSX_ARCHITECTURES=arm64
    -DCMAKE_INSTALL_PREFIX="$WORKER_INSTALL"
    -DCMAKE_PROJECT_Cycles_INCLUDE="$ROOT/src/worker/cmake-hook.cmake"
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5
    -DWITH_CYCLES_NATIVE_ONLY=ON
    -DWITH_STRICT_BUILD_OPTIONS=ON
    -DBUILD_TESTING=OFF)
  local feature
  for feature in "${FEATURES_ON[@]}"; do CONFIGURE+=("-DWITH_CYCLES_$feature=ON"); done
  for feature in "${FEATURES_OFF[@]}"; do CONFIGURE+=("-DWITH_CYCLES_$feature=OFF"); done
  { echo "# Cyclex macOS worker build $STAMP"; repo_info; cmake --version | head -1; xcodebuild -version; } >"$LOG" 2>&1

  echo "==> Worker log: $LOG"
  cmake "${CONFIGURE[@]}" >>"$LOG" 2>&1 &
  local pid=$!
  spinner "Configuring Cycles" "$pid"
  if ! wait "$pid"; then tail -45 "$LOG"; echo "CONFIGURE FAILED"; exit 1; fi
  set +e
  cmake --build "$WORKER_BUILD" --config Release --target install --parallel "$JOBS" 2>&1 | progress_bar "Building Cycles + worker ($JOBS jobs)"
  local status=${PIPESTATUS[0]}
  set -e
  if [ "$status" -ne 0 ]; then
    echo "==> Errors:"; grep -E 'error:|undefined symbol|ld: ' "$LOG" | sort -u | head -40
    echo "BUILD FAILED (full log: $LOG)"; exit 1
  fi
  local worker="$WORKER_INSTALL/cyclex_worker"
  [ -x "$worker" ] || { echo "Worker missing after install: $worker"; exit 1; }
  { echo "# result"; file "$worker"; shasum -a 256 "$worker"; otool -L "$worker"; } >>"$LOG" 2>&1
  echo "==> Worker (CPU + Metal, OIDN): $worker"
}

stage_plugin() {
  local LOG="$LOGS/macos-plugin-$STAMP.log"
  local SDK="${C4D_SDK_DIR:-}"
  [ -n "$SDK" ] && [ -f "$SDK/CMakeLists.txt" ] && [ -d "$SDK/frameworks/cinema.framework" ] ||
    { echo "Cinema 4D SDK 2026.3 not found. Set C4D_SDK_DIR in .env (absolute path)."; exit 1; }
  grep -q 'MAXON_API_ABI_VERSION 2026000' "$SDK/frameworks/core.framework/source/maxon/apibase_version.h" ||
    { echo "Unexpected SDK ABI in $SDK (need 2026000)."; exit 1; }
  mkdir -p "$PLUGIN_BUILD"
  # Only our module; SDK examples are not built and the SDK folder is not modified.
  local PATHS="$PLUGIN_BUILD/module-paths.txt"
  printf 'MODULE %s/src/plugin\n' "$ROOT" >"$PATHS"
  { echo "# Cyclex macOS plugin build $STAMP"; repo_info; echo "# sdk $SDK"; cmake --version | head -1; xcodebuild -version; } >"$LOG" 2>&1

  echo "==> Plugin log: $LOG"
  cmake -S "$SDK" -B "$PLUGIN_BUILD" -G Xcode \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$MACOS_DEPLOYMENT_TARGET" \
    -DCMAKE_CXX_FLAGS="-ferror-limit=0" \
    -DMAXON_SDK_CUSTOM_PATHS_FILE="$PATHS" >>"$LOG" 2>&1 &
  local pid=$!
  spinner "Configuring SDK project" "$pid"
  if ! wait "$pid"; then tail -45 "$LOG"; echo "CONFIGURE FAILED"; exit 1; fi
  set +e
  cmake --build "$PLUGIN_BUILD" --config Release --target plugin -- -parallelizeTargets \
    -IDEBuildingContinueBuildingAfterErrors=YES 'OTHER_CPLUSPLUSFLAGS=$(inherited) -ferror-limit=0' 2>&1 |
    xcode_progress "Building Cyclex plugin"
  local status=${PIPESTATUS[0]}
  set -e
  if [ "$status" -ne 0 ]; then
    echo "==> Errors:"
    grep -E 'error:|undefined symbol|ld: ' "$LOG" | sed "s|$ROOT/||g" | sort -u >"$LOG.errors"
    head -60 "$LOG.errors"; echo "==> $(wc -l <"$LOG.errors" | tr -d ' ') unique error lines (all: $LOG.errors)"
    echo "BUILD FAILED (full log: $LOG)"; exit 1
  fi
  PLUGIN_BINARY="$(find "$PLUGIN_BUILD" -path '*Release*' -name 'plugin.xlib' -type f | head -1)"
  [ -n "$PLUGIN_BINARY" ] || { echo "plugin.xlib not found under $PLUGIN_BUILD"; exit 1; }
  # Development layout: Cinema can load the plugin straight from the SDK output folder
  # (Preferences > Plugins > search path); link the built worker beside it.
  if [ -x "$WORKER_INSTALL/cyclex_worker" ]; then
    ln -sfn ../../../../../cycles-install-macos "$(dirname "$PLUGIN_BINARY")/worker"
  fi
  { echo "# result"; file "$PLUGIN_BINARY"; shasum -a 256 "$PLUGIN_BINARY"; otool -L "$PLUGIN_BINARY"; } >>"$LOG" 2>&1
  echo "==> Plugin: $PLUGIN_BINARY"
}

stage_package() {
  # Result: dist/Cyclex-macos-<version>/{Cyclex/,Install.command,README.*} + the same as .zip.
  # Cyclex/ is the plugin folder as installed: Cyclex.xlib, res/, worker/, licenses/.
  local version; version="$(date +%Y.%m.%d-%H%M)"
  local package="$DIST/Cyclex-macos-$version"
  local plugin="$package/Cyclex"
  # dist/ keeps one unpacked package, the newest; every build's .zip archive stays.
  find "$DIST" -mindepth 1 -maxdepth 1 -type d -name 'Cyclex-macos-*' -exec rm -rf {} + 2>/dev/null || true
  [ -x "$WORKER_INSTALL/cyclex_worker" ] && [ -d "$WORKER_INSTALL/lib" ] && [ -d "$WORKER_INSTALL/source" ] ||
    { echo "Worker install incomplete: $WORKER_INSTALL"; exit 1; }
  mkdir -p "$plugin/worker"
  cp "$PLUGIN_BINARY" "$plugin/Cyclex.xlib"
  rsync -a --exclude '.DS_Store' "$ROOT/src/plugin/res/" "$plugin/res/"
  # Python commands (prototypes), e.g. Import *.blend (early); Cinema loads the .pyp files.
  rsync -a --exclude '.DS_Store' "$ROOT/src/plugin/python/" "$plugin/python/"
  # Only what the worker needs at runtime; older binaries left in the install tree stay out.
  cp "$WORKER_INSTALL/cyclex_worker" "$plugin/worker/cyclex_worker"
  for dir in lib source license; do
    [ -d "$WORKER_INSTALL/$dir" ] && rsync -a --exclude '.DS_Store' "$WORKER_INSTALL/$dir/" "$plugin/worker/$dir/"
  done
  rsync -a --exclude '.DS_Store' "$ROOT/licenses/" "$plugin/licenses/"
  cp "$ROOT/LICENSE" "$plugin/LICENSE"
  cp "$ROOT/docs/user/README.en.md" "$plugin/README.en.md"
  cp "$ROOT/docs/user/README.ru.md" "$plugin/README.ru.md"
  printf 'Cyclex %s (macOS, Apple Silicon only, macOS %s or later)\nInstall: double-click Install.command, or copy the Cyclex folder into the Cinema 4D plugins folder.\n' \
    "$version" "$MACOS_DEPLOYMENT_TARGET" >"$plugin/VERSION.txt"
  cp "$ROOT/scripts/macos/Install.command" "$package/Install.command"
  chmod +x "$package/Install.command"
  cp "$ROOT/docs/user/README.en.md" "$package/README.en.md"
  cp "$ROOT/docs/user/README.ru.md" "$package/README.ru.md"
  ditto -c -k --sequesterRsrc --keepParent "$package" "$package.zip"
  echo
  echo "BUILD OK. Package: $package"
  echo "Archive for other Macs: $package.zip (older archives are kept in dist/)"
  echo "Not installed and not run. Install here: bash scripts/macos/install.sh [2026|2027]"
}

case "$TARGET" in
  deps)   stage_deps ;;
  worker) stage_worker ;;
  plugin) stage_plugin ;;
  all)    stage_deps; stage_worker; stage_plugin; stage_package ;;
  *) echo "Usage: bash scripts/macos/build.sh [all|deps|worker|plugin]"; exit 2 ;;
esac
