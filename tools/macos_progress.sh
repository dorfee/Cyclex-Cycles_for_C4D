#!/bin/bash
# Shared Brew-style progress helpers for tools/*_macos.sh. Requires $LOG.
# Brew-style progress: one updating line with a bar from make's "[ NN%]" markers.
# The full output still goes to the log; nothing is hidden on failure.
# A line wider than the terminal wraps and \r then redraws only its last row, so the
# status line is clipped to the current width (re-read each time: window may resize).
status_line() { # text
  local cols; cols="$(tput cols 2>/dev/null || echo 80)"; [ "$cols" -gt 1 ] || cols=80
  printf '\r\033[K%s' "${1:0:$((cols - 1))}"
}
progress_bar() { # label
  local label="$1" pct=0 line width=30 filled bar last=""
  local spin='|/-\' i=0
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
