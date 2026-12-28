#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Shared settings and helpers for scripts/macos/*.sh. Source it, do not run it.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
# In a linked git worktree deps/ and a missing .env come from the main checkout; build/ and
# dist/ stay in the worktree. MAIN_CHECKOUT equals ROOT everywhere else.
GIT_COMMON="$(cd "$ROOT" && cd "$(git rev-parse --git-common-dir 2>/dev/null || echo .)" && pwd)"
MAIN_CHECKOUT="$ROOT"
[ "$(basename "$GIT_COMMON")" = ".git" ] && MAIN_CHECKOUT="$(dirname "$GIT_COMMON")"
ENV_FILE="$ROOT/.env"
[ -f "$ENV_FILE" ] || ENV_FILE="$MAIN_CHECKOUT/.env"
if [ -z "${CYCLEX_DEPS_DIR:-}" ] && [ -f "$ENV_FILE" ]; then
  CYCLEX_DEPS_DIR="$(sed -n 's/^[[:space:]]*CYCLEX_DEPS_DIR[[:space:]]*=//p' "$ENV_FILE" | tail -1 | tr -d '"\r')"
fi
DEPS="${CYCLEX_DEPS_DIR:-$MAIN_CHECKOUT/deps}"
BUILD="$ROOT/build"
DIST="$ROOT/dist"
LOGS="$BUILD/logs"

# Pins: same Cycles as Windows; macOS arm64 libraries = the gitlink of that Cycles revision.
CYCLES_REMOTE="https://github.com/blender/cycles.git"
CYCLES_SHA="b3f6262640f1a2f2d10b55b6ffccbf310ce0f981"
MAC_LIBS_REMOTE="https://projects.blender.org/blender/lib-macos_arm64.git"
MAC_LIBS_SHA="15fb54980d88e6e1a19ae050faf5fbbd1db6364c"
# The pins before the current ones: the only revisions that build.sh deps upgrades in place.
CYCLES_SHA_PREVIOUS="a456b761034dda42c32eef9f4aae0fa5a5c9f604"
MAC_LIBS_SHA_PREVIOUS="5a140a8ccc8c070221b1b06e2c6f89f136c5758d"

# Oldest macOS the plugin loads on: Cinema 4D 2026 requires macOS 14 (Sonoma). Without it
# Xcode targets the build machine's own macOS and the plugin refuses to load on older systems.
MACOS_DEPLOYMENT_TARGET="14.0"

CYCLES_SOURCE="$DEPS/cycles-source"
MAC_LIBS="$CYCLES_SOURCE/lib/macos_arm64"
WORKER_BUILD="$BUILD/cycles-macos"
WORKER_INSTALL="$BUILD/cycles-install-macos"
# One level below build/: the dev worker symlink in build.sh depends on this depth.
PLUGIN_BUILD="$BUILD/c4d-macos"

# .env in the repository root (KEY=VALUE); variables already set in the shell win.
load_env() {
  local file="$ENV_FILE" key value
  [ -f "$file" ] || return 0
  while IFS='=' read -r key value || [ -n "$key" ]; do
    key="$(printf '%s' "$key" | tr -d '[:space:]')"
    case "$key" in ''|\#*) continue;; esac
    value="${value%$'\r'}"; value="${value#\"}"; value="${value%\"}"
    [ -z "${!key:-}" ] && export "$key=$value"
  done <"$file"
  return 0
}

# One build at a time per repository, whatever worktree it starts in.
acquire_build_lock() {
  local lock="$GIT_COMMON/cyclex-build.lock.d"
  [ "$(basename "$GIT_COMMON")" = ".git" ] || return 0
  mkdir "$lock" 2>/dev/null || {
    echo "Another Cyclex build is running: $(cat "$lock/owner" 2>/dev/null || echo unknown)."
    echo "If that process is gone (killed build), delete $lock and retry."; exit 1; }
  trap 'rm -rf "$GIT_COMMON/cyclex-build.lock.d"' EXIT
  echo "pid $$, $ROOT" >"$lock/owner"
}

require_mac() {
  [ "$(uname -s)" = "Darwin" ] && [ "$(uname -m)" = "arm64" ] || { echo "Run on Apple Silicon macOS."; exit 1; }
  xcodebuild -version >/dev/null 2>&1 || { echo "Xcode is not selected (xcode-select -s /Applications/Xcode.app)."; exit 1; }
}

expect_rev() { # path expected
  local actual
  actual="$(git -C "$1" rev-parse HEAD 2>/dev/null || true)"
  [ "$actual" = "$2" ] || { echo "Unexpected revision in $1: ${actual:-none} (expected $2). Run: bash scripts/macos/build.sh deps"; exit 1; }
}

repo_info() {
  git -C "$ROOT" rev-parse HEAD 2>/dev/null && git -C "$ROOT" rev-parse --abbrev-ref HEAD 2>/dev/null || echo "(no git metadata)"
}

# --- Progress (Brew-style one-line status; full output always goes to $LOG) ---
# A line wider than the terminal wraps and \r redraws only its last row, so the
# status line is clipped to the current width (re-read each time: window may resize).
status_line() { # text
  local cols; cols="$(tput cols 2>/dev/null || echo 80)"; [ "$cols" -gt 1 ] || cols=80
  printf '\r\033[K%s' "${1:0:$((cols - 1))}"
}
# make prints "[ NN%]" markers.
progress_bar() { # label
  local label="$1" pct=0 line width=30 filled bar last="" spin='|/-\' i=0
  while IFS= read -r line; do
    printf '%s\n' "$line" >>"$LOG"
    if [[ "$line" =~ ^\[[[:space:]]*([0-9]+)%\] ]]; then pct="${BASH_REMATCH[1]}"; last="${line#*] }"; fi
    if [ -t 1 ]; then
      filled=$((pct * width / 100)); bar="$(printf '%*s' "$filled" '' | tr ' ' '#')$(printf '%*s' $((width - filled)) '' | tr ' ' '-')"
      i=$(((i + 1) % 4))
      status_line "$(printf '==> %s %s [%s] %3d%%  %s' "$label" "${spin:$i:1}" "$bar" "$pct" "$last")"
    fi
  done
  [ -t 1 ] && printf '\r\033[K'
  return 0
}
spinner() { # label pid
  local label="$1" pid="$2" spin='|/-\' i=0 start=$SECONDS
  while kill -0 "$pid" 2>/dev/null; do
    [ -t 1 ] && status_line "$(printf '==> %s %s %ds' "$label" "${spin:$i:1}" $((SECONDS - start)))"
    i=$(((i + 1) % 4)); sleep 0.2
  done
  [ -t 1 ] && printf '\r\033[K'
  return 0
}
# Xcode prints no percentages: count compiled files and show the latest one.
xcode_progress() { # label
  local label="$1" line count=0 last="" spin='|/-\' i=0
  while IFS= read -r line; do
    printf '%s\n' "$line" >>"$LOG"
    case "$line" in
      CompileC\ *|SwiftCompile\ *|Ld\ *|Libtool\ *) count=$((count + 1)); last="${line##*/}"; last="${last%% *}";;
    esac
    if [ -t 1 ]; then
      i=$(((i + 1) % 4))
      status_line "$(printf '==> %s %s %4d steps  %s' "$label" "${spin:$i:1}" "$count" "$last")"
    fi
  done
  [ -t 1 ] && printf '\r\033[K'
  return 0
}
