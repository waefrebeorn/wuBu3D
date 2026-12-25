#!/bin/sh
# wait_for — one blocking tool call instead of repeated sleep-polls.
#
# The measured history on this worktree: 2,065 terminal calls were `sleep N; check ...`
# and those calls alone held the agent for 107.3 h — half of all terminal tool time
# (212.8 h over 37,850 calls, /opt/data/state.db). The top poll was `sleep 290` (256
# calls). Each poll burns a full tool round-trip, and a sleep fixed at 290 s oversleeps
# by minutes on a job that finished in 10 s. This script waits on the condition itself
# and returns the moment it is true; the caller pays one call, not N.
#
# usage:
#   sh tools/wait_for.sh [--timeout SEC] [--interval SEC] FILE...        # all files appear
#   sh tools/wait_for.sh [--timeout SEC] --pid PID...                    # processes exit
#   sh tools/wait_for.sh [--timeout SEC] --grep PATTERN FILE...          # pattern appears
#
# timeouts are seconds (default 900; 0 = no limit); interval is seconds (default 0.25).
# exit: 0 condition met, 1 timeout, 2 usage error.
set -u
TIMEOUT=900
INTERVAL=0.25
MODE=files
PATTERN=
PIDS=
FILES=

usage() {
    sed -n 's/^#   //p' "$0" | sed -n '/^sh tools\/wait_for.sh/p' >&2
    exit 2
}

while [ $# -gt 0 ]; do
    case "$1" in
        --timeout) [ $# -ge 2 ] || usage; TIMEOUT=$2; shift 2 ;;
        --interval) [ $# -ge 2 ] || usage; INTERVAL=$2; shift 2 ;;
        --pid) MODE=pid; shift
            while [ $# -gt 0 ]; do PIDS="$PIDS $1"; shift; done ;;
        --grep) MODE=grep; [ $# -ge 2 ] || usage; PATTERN=$2; shift 2 ;;
        -h|--help) usage ;;
        --*) usage ;;
        *) FILES="$FILES $1"; shift ;;
    esac
done

case "$MODE" in
    pid) [ -n "$PIDS" ] || usage ;;
    grep) [ -n "$PATTERN" ] || usage ;;
    *) [ -n "$FILES" ] || usage ;;
esac

start=$(date +%s)
check() {
    case "$MODE" in
        pid)
            for p in $PIDS; do kill -0 "$p" 2>/dev/null && return 1; done
            return 0 ;;
        grep)
            for f in $FILES; do
                [ -f "$f" ] && grep -q -- "$PATTERN" "$f" 2>/dev/null && return 0
            done
            return 1 ;;
        *)
            for f in $FILES; do [ -e "$f" ] || return 1; done
            return 0 ;;
    esac
}

while :; do
    if check; then
        case "$MODE" in
            pid) echo "wait_for: exited ($PIDS) after $(( $(date +%s) - start ))s" ;;
            grep) echo "wait_for: '$PATTERN' found after $(( $(date +%s) - start ))s" ;;
            *) echo "wait_for: present after $(( $(date +%s) - start ))s$FILES" ;;
        esac
        exit 0
    fi
    if [ "$TIMEOUT" -gt 0 ] && [ $(( $(date +%s) - start )) -ge "$TIMEOUT" ]; then
        echo "wait_for: TIMEOUT after ${TIMEOUT}s ($MODE${PATTERN:+ $PATTERN}$FILES$PIDS)" >&2
        exit 1
    fi
    sleep "$INTERVAL"
done
