#!/usr/bin/env bash
# Tests snap/local/notepadqq-launch.sh: Chromium's sandbox stays on where user namespaces work, and is turned off
# (with a note on stderr) only where they do not. A fake `unshare` stands in for the system's, so that both cases run
# on any machine.
#
# Usage: snap-launch-test.sh <path to notepadqq-launch.sh>
set -u

declare -r LAUNCH="$1"
declare -i failures=0
declare -r WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# Writes a fake unshare that exits with the given status.
fake_unshare() {
    mkdir -p "$WORK/bin"
    printf '#!/bin/sh\nexit %s\n' "$1" > "$WORK/bin/unshare"
    chmod +x "$WORK/bin/unshare"
}

# Runs the launcher with the given initial flags and prints the flags the app would get, or "<unset>".
flags_after_launch() {
    SNAP="$WORK/snap" PATH="$WORK/bin:$PATH" QTWEBENGINE_CHROMIUM_FLAGS="$1" \
        bash "$LAUNCH" bash -c 'printf "%s" "${QTWEBENGINE_CHROMIUM_FLAGS-<unset>}"' 2> "$WORK/stderr"
}

expect() {
    if [[ "$2" != "$3" ]]; then
        echo "FAIL: $1: expected '$3', got '$2'"
        failures+=1
    else
        echo "PASS: $1"
    fi
}

# User namespaces work: the sandbox stays on, nothing is added and nothing is reported.
fake_unshare 0
expect "sandbox stays on" "$(flags_after_launch '')" ""
expect "no note when the sandbox stays on" "$(cat "$WORK/stderr")" ""

# They do not: --no-sandbox is added in front of the flags already set, and stderr says why.
fake_unshare 1
expect "sandbox off without user namespaces" "$(flags_after_launch '')" "--no-sandbox"
expect "other flags are kept" "$(flags_after_launch '--disable-gpu')" "--no-sandbox --disable-gpu"
expect "note on stderr" "$(cat "$WORK/stderr")" \
    "notepadqq: user namespaces are not available, so the editor runs without Chromium's sandbox"

exit $(( failures > 0 ))
