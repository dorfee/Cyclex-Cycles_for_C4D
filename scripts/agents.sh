#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Parallel work of several agents: one git worktree and one branch per task.
# Rules: AGENTS.md, "Parallel work". Works in Git Bash (Windows) and on macOS (bash 3.2).
#
#   bash scripts/agents.sh status            who works where, files changed in two places, locks
#   bash scripts/agents.sh start <name>      .worktrees/<name> on branch agent/<name>
#   bash scripts/agents.sh land              fast-forward the integration branch to this task
#   bash scripts/agents.sh remove <name>     delete a landed worktree and its branch
#   bash scripts/agents.sh lock c4d "<why>"  take Cinema 4D (start, install, scenes) for one agent
#   bash scripts/agents.sh unlock c4d
#
# The integration branch is whatever the main checkout has checked out (main; macos on the Mac).
# Never builds, tests, pushes, stashes or discards anything.
set -euo pipefail

die() { echo "agents.sh: $*" >&2; exit 1; }

HERE="$(git rev-parse --show-toplevel)" || die "not inside the repository"
COMMON="$(git rev-parse --path-format=absolute --git-common-dir)"
MAIN="$(dirname "$COMMON")"
TARGET="$(git -C "$MAIN" symbolic-ref --quiet --short HEAD)" || die "the main checkout $MAIN is on a detached HEAD"
LOCKS="$COMMON/cyclex-locks"

worktrees() { git -C "$MAIN" worktree list --porcelain | tr -d '\r' | sed -n 's/^worktree //p'; }

# Files of a worktree that differ from the integration branch: committed, uncommitted, new.
changed_files() { # worktree
  { git -C "$1" -c core.quotePath=false diff --name-only "$TARGET...HEAD"
    git -C "$1" -c core.quotePath=false --no-optional-locks diff --name-only HEAD
    git -C "$1" -c core.quotePath=false ls-files --others --exclude-standard
  } 2>/dev/null | sort -u
}

check_name() {
  # Short names: MSVC build trees below .worktrees/<name>/build run into the Windows path limit.
  [[ "$1" =~ ^[a-z0-9][a-z0-9-]{0,23}$ ]] || die "name: 1-24 characters a-z, 0-9, '-' (for example m14-mixing)"
}

cmd_status() {
  local tree branch files count all=""
  echo "Integration branch: $TARGET ($MAIN)"
  while IFS= read -r tree; do
    [ -d "$tree" ] || { echo; echo "$tree: folder is missing (git worktree prune)"; continue; }
    branch="$(git -C "$tree" symbolic-ref --quiet --short HEAD || echo 'detached HEAD')"
    files="$(changed_files "$tree")"
    count=0; [ -z "$files" ] || count="$(printf '%s\n' "$files" | wc -l | tr -d ' ')"
    echo; echo "[$branch] $tree: $count changed file(s)"
    [ -n "$files" ] || continue
    printf '%s\n' "$files" | sed 's/^/    /'
    all="$all$(printf '%s\n' "$files" | awk -v b="$branch" '{ print $0 "\t" b }')"$'\n'
  done < <(worktrees)
  echo; echo "Changed in more than one place:"
  printf '%s' "$all" | awk -F '\t' '
    { n[$1]++; who[$1] = who[$1] (n[$1] > 1 ? ", " : "") $2 }
    END { for (f in n) if (n[f] > 1) { print "    " f "  <- " who[f]; hit = 1 } if (!hit) print "    none" }' | sort
  echo; echo "Locks:"
  if [ -d "$LOCKS/c4d" ]; then echo "    c4d: $(cat "$LOCKS/c4d/owner" 2>/dev/null || echo unknown)"; else echo "    c4d: free"; fi
}

cmd_start() {
  local name="${1:-}"; check_name "$name"
  local tree="$MAIN/.worktrees/$name"
  [ ! -e "$tree" ] || die "$tree already exists: another agent may own it, choose another name"
  git -C "$MAIN" worktree add -b "agent/$name" "$tree" "$TARGET"
  if [ -n "$(git -C "$MAIN" --no-optional-locks status --porcelain)" ]; then
    echo "Note: the main checkout has uncommitted changes; they are not in the new worktree."
  fi
  echo "Work only in: $tree"
}

# IDs added in different places of the file merge without a git conflict.
check_ids() {
  local twice
  twice="$(git show HEAD:src/plugin/source/plugin_ids.h | grep -oE '= *[0-9]{10}' | tr -d '= ' | sort | uniq -d)"
  [ -z "$twice" ] || die "plugin_ids.h assigns an ID twice: $(echo $twice). Renumber the one that has not landed."
  twice="$(git show HEAD:docs/TODO.md | sed -nE 's/^\| *([A-Z]+[0-9]+(\.[0-9]+)?[a-z]?)( P[0-9][^|]*)? *\|.*/\1/p' | sort | uniq -d)"
  [ -z "$twice" ] || die "docs/TODO.md uses an ID twice: $(echo $twice). Renumber the one that has not landed."
}

cmd_land() {
  local branch; branch="$(git symbolic-ref --quiet --short HEAD)" || die "detached HEAD"
  [ "$HERE" != "$MAIN" ] || die "run it in the task worktree, not in the main checkout"
  [ -z "$(git status --porcelain)" ] || die "uncommitted changes: commit them first"
  git merge-base --is-ancestor "$TARGET" HEAD ||
    die "$TARGET has moved: run 'git rebase $TARGET', review the result, then land again"
  check_ids
  # Fast-forward only: when two agents land at once, git lets one through and the other rebases.
  git -C "$MAIN" merge --ff-only "$branch" ||
    die "not landed. If the main checkout has uncommitted changes in these files, leave them alone: wait for their author or ask the user."
  echo "Landed $branch in $TARGET (not pushed, not built)."
}

cmd_remove() {
  local name="${1:-}"; check_name "$name"
  local tree="$MAIN/.worktrees/$name" branch="agent/$name"
  [ -d "$tree" ] || die "no worktree $tree"
  [ "$HERE" != "$(git -C "$tree" rev-parse --show-toplevel)" ] || die "run it from the main checkout"
  git -C "$MAIN" merge-base --is-ancestor "$branch" "$TARGET" || die "$branch has commits that are not in $TARGET"
  [ -z "$(ls -A "$tree/dist" 2>/dev/null)" ] || die "$tree/dist holds packages: move or delete them first"
  # Without --force git itself refuses a worktree with modified or untracked files.
  git -C "$MAIN" worktree remove "$tree"
  git -C "$MAIN" branch -d "$branch"
}

cmd_lock() {
  [ "${1:-}" = "c4d" ] && [ -n "${2:-}" ] || die 'usage: lock c4d "<what for>"'
  mkdir -p "$LOCKS"
  # mkdir is atomic: exactly one of two simultaneous calls succeeds.
  mkdir "$LOCKS/c4d" 2>/dev/null || die "c4d is taken: $(cat "$LOCKS/c4d/owner" 2>/dev/null || echo unknown)"
  printf '%s | %s | %s\n' "$HERE" "$(date '+%Y-%m-%d %H:%M')" "$2" >"$LOCKS/c4d/owner"
  echo "Locked c4d."
}

cmd_unlock() {
  [ "${1:-}" = "c4d" ] || die "usage: unlock c4d"
  [ -d "$LOCKS/c4d" ] || { echo "c4d is already free."; return 0; }
  local owner; owner="$(cat "$LOCKS/c4d/owner" 2>/dev/null || true)"
  case "$owner" in
    "$HERE | "*) ;;
    *) die "c4d belongs to another worktree: ${owner:-unknown}. If it is abandoned, ask the user, then delete $LOCKS/c4d" ;;
  esac
  rm -f "$LOCKS/c4d/owner"; rmdir "$LOCKS/c4d"
  echo "Unlocked c4d."
}

command="${1:-status}"; [ $# -eq 0 ] || shift
case "$command" in
  status|start|land|remove|lock|unlock) "cmd_$command" "$@" ;;
  *) die "unknown command '$command'; see the header of scripts/agents.sh" ;;
esac
