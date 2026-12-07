#!/bin/sh
set -eu

# cc is also the C compiler's name; hand anything that looks like a compile to the real one
if [ "$(basename "$0")" = cc ] && [ -x /usr/bin/cc ]; then
  case "${1:-}" in
    '' | -d | -p | -h | --help) ;;
    -*) exec /usr/bin/cc "$@" ;;
  esac
  for arg in "$@"; do
    case "$arg" in
      --) break ;;
      *.c | *.o | *.s | *.S | *.a | *.m | *.cc | *.cpp) exec /usr/bin/cc "$@" ;;
    esac
  done
fi

PROJECTS_FILE="${XDG_CONFIG_HOME:-$HOME/.config}/cc/projects"

usage() {
  cat <<EOF
cc - manage Claude Code sessions in tmux

  cc                              list sessions
  cc NAME [DIR] [-- FLAGS]        attach to NAME, or create it and start claude
  cc -p PROJECT NAME [-- FLAGS]   same, using PROJECT's dir and flags
  cc -d ...                       same, without attaching
  cc new [-d] [-p PROJECT] NAME [DIR] [-- FLAGS]   create; fail if NAME exists
  cc attach NAME                  attach; fail if NAME is missing
  cc restart [-d] NAME            kill and recreate with the same dir and flags
  cc kill NAME...                 kill sessions
  cc kill --all [-y]              kill every session
  cc projects                     show configured projects

DIR defaults to the dir of PROJECT, or of a project called NAME, else the
current directory. FLAGS are passed to claude, after the project's own flags.

Projects: $PROJECTS_FILE
  NAME DIR [CLAUDE FLAGS...]
EOF
}

die() {
  echo "cc: $*" >&2
  exit 1
}

valid_name() {
  case "$1" in
    '' | -* | *[!A-Za-z0-9_-]*) die "invalid session name '$1' (letters, digits, - and _ only)" ;;
  esac
}

exists() {
  tmux has-session -t "=$1" 2>/dev/null
}

option() {
  tmux show-options -t "=$1:" -qv "$2" 2>/dev/null || true
}

current_session() {
  if [ -n "${TMUX:-}" ]; then
    tmux display-message -p '#S' 2>/dev/null || true
  fi
}

quote() {
  printf "'%s'" "$(printf '%s' "$1" | sed "s/'/'\\\\''/g")"
}

project_line() {
  [ -f "$PROJECTS_FILE" ] || return 0
  awk -v n="$1" '$1 == n && $1 !~ /^#/ { print; exit }' "$PROJECTS_FILE"
}

project_dir() {
  dir=$(project_line "$1" | awk '{ print $2 }')
  case "$dir" in
    "~" | "~/"*) dir="$HOME${dir#\~}" ;;
  esac
  printf '%s' "$dir"
}

project_flags() {
  project_line "$1" | awk '{ $1 = ""; $2 = ""; sub(/^ +/, ""); print }'
}

go() {
  if [ -n "${TMUX:-}" ]; then
    exec tmux switch-client -t "=$1"
  fi
  exec tmux attach-session -t "=$1"
}

# create NAME DIR FLAGS   (FLAGS is a shell-quoted string)
create() {
  [ -d "$2" ] || die "no such directory: $2"
  dir=$(cd "$2" && pwd)
  # state is set from inside the pane so it tracks claude exiting to the shell
  cmd="tmux set-option @cc_state claude; claude --remote-control '$1' $3; tmux set-option @cc_state shell; exec \"\${SHELL:-/bin/sh}\""
  tmux new-session -d -s "$1" -c "$dir" "$cmd"
  tmux set-option -t "=$1:" @cc_dir "$dir"
  tmux set-option -t "=$1:" @cc_flags "$3"
}

# open STRICT ARGS...   STRICT=1 fails when the session already exists
open() {
  strict=$1
  shift
  detach=0
  project=""
  while [ $# -gt 0 ]; do
    case "$1" in
      -d)
        detach=1
        shift
        ;;
      -p)
        [ $# -ge 2 ] || die "-p needs a project name"
        project=$2
        shift 2
        [ -n "$(project_line "$project")" ] || die "unknown project '$project' (see: cc projects)"
        ;;
      *) break ;;
    esac
  done
  [ $# -ge 1 ] || die "missing session name"
  name=$1
  shift
  valid_name "$name"
  project=${project:-$name}

  dir=""
  if [ $# -gt 0 ] && [ "$1" != "--" ]; then
    dir=$1
    shift
  fi
  extra=""
  if [ $# -gt 0 ]; then
    [ "$1" = "--" ] || die "unexpected argument '$1' (claude flags go after --)"
    shift
    for arg in "$@"; do
      extra="$extra $(quote "$arg")"
    done
  fi

  if exists "$name"; then
    [ "$strict" = 0 ] || die "session '$name' already exists"
    if [ "$detach" = 1 ]; then
      echo "$name already running"
      return
    fi
    go "$name"
  fi

  if [ -z "$dir" ]; then
    dir=$(project_dir "$project")
  fi
  create "$name" "${dir:-$PWD}" "$(project_flags "$project")$extra"
  if [ "$detach" = 1 ]; then
    echo "started $name"
    return
  fi
  go "$name"
}

cmd_ls() {
  sessions=$(tmux list-sessions -F '#{session_name}|#{@cc_state}|#{session_attached}|#{session_created}|#{?@cc_dir,#{@cc_dir},#{session_path}}' 2>/dev/null || true)
  if [ -z "$sessions" ]; then
    echo "no sessions"
    return
  fi
  printf '%s\n' "$sessions" | awk -F'|' -v now="$(date +%s)" -v home="$HOME" '
    function age(s) {
      if (s >= 86400) return int(s / 86400) "d" int(s % 86400 / 3600) "h"
      if (s >= 3600) return int(s / 3600) "h" int(s % 3600 / 60) "m"
      return int(s / 60) "m"
    }
    {
      name[NR] = $1
      state[NR] = $2 == "" ? "?" : $2
      attached[NR] = $3 > 0 ? "yes" : "no"
      up[NR] = age(now - $4)
      dir[NR] = index($5, home) == 1 ? "~" substr($5, length(home) + 1) : $5
      if (length($1) > width) width = length($1)
    }
    END {
      if (width < 4) width = 4
      fmt = "%-" width "s  %-6s  %-8s  %-6s  %s\n"
      printf fmt, "NAME", "STATE", "ATTACHED", "UPTIME", "DIR"
      for (i = 1; i <= NR; i++) printf fmt, name[i], state[i], attached[i], up[i], dir[i]
    }'
}

cmd_attach() {
  [ $# -eq 1 ] || die "usage: cc attach NAME"
  exists "$1" || die "no such session: $1"
  go "$1"
}

cmd_restart() {
  detach=0
  if [ "${1:-}" = "-d" ]; then
    detach=1
    shift
  fi
  [ $# -eq 1 ] || die "usage: cc restart [-d] NAME"
  name=$1
  valid_name "$name"
  exists "$name" || die "no such session: $name"

  # killing our own session would kill this script, so hand off to the tmux server
  if [ -z "${CCS_HANDOFF:-}" ] && [ "$(current_session)" = "$name" ]; then
    self=$(cd "$(dirname "$0")" && pwd)/$(basename "$0")
    exec tmux run-shell -b "CCS_HANDOFF=1 $(quote "$self") restart -d $name"
  fi

  dir=$(option "$name" @cc_dir)
  if [ -z "$dir" ]; then
    dir=$(tmux display-message -p -t "=$name:" '#{session_path}')
  fi
  flags=$(option "$name" @cc_flags)

  tmux kill-session -t "=$name"
  create "$name" "$dir" "$flags"
  if [ "$detach" = 1 ]; then
    echo "restarted $name"
    return
  fi
  go "$name"
}

kill_all() {
  names=$(tmux list-sessions -F '#{session_name}' 2>/dev/null || true)
  if [ -z "$names" ]; then
    echo "no sessions"
    return
  fi
  if [ "$1" != "-y" ]; then
    [ -t 0 ] || die "refusing to kill all sessions without -y"
    printf 'kill %s sessions? [y/N] ' "$(printf '%s\n' "$names" | wc -l | tr -d ' ')"
    read -r answer
    case "$answer" in
      y | Y | yes) ;;
      *) die "aborted" ;;
    esac
  fi
  # our own session goes last, since killing it kills this script
  here=$(current_session)
  printf '%s\n' "$names" | while IFS= read -r name; do
    if [ "$name" != "$here" ]; then
      tmux kill-session -t "=$name" && echo "killed $name"
    fi
  done
  if [ -n "$here" ]; then
    tmux kill-session -t "=$here"
  fi
}

cmd_kill() {
  [ $# -ge 1 ] || die "usage: cc kill NAME... | --all [-y]"
  if [ "$1" = "--all" ]; then
    kill_all "${2:-}"
    return
  fi
  for name in "$@"; do
    exists "$name" || die "no such session: $name"
  done
  for name in "$@"; do
    tmux kill-session -t "=$name" && echo "killed $name"
  done
}

cmd_projects() {
  if [ ! -f "$PROJECTS_FILE" ]; then
    echo "no projects file; create $PROJECTS_FILE with lines of: NAME DIR [CLAUDE FLAGS...]"
    return
  fi
  grep -Ev '^[[:space:]]*(#|$)' "$PROJECTS_FILE" || echo "no projects in $PROJECTS_FILE"
}

command -v tmux >/dev/null || die "tmux not found"

case "${1:-ls}" in
  ls | list) cmd_ls ;;
  new) shift; open 1 "$@" ;;
  attach | a) shift; cmd_attach "$@" ;;
  restart) shift; cmd_restart "$@" ;;
  kill | k) shift; cmd_kill "$@" ;;
  projects) cmd_projects ;;
  help | -h | --help) usage ;;
  *) open 0 "$@" ;;
esac
