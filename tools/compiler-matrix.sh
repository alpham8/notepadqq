#!/usr/bin/env bash
#
# Builds Notepadqq with every available compiler, one after another, runs the tests and reports the
# compiler warnings in Notepadqq's own code (src/ui/libs is left out).
#
# Environments, each with its own build directory build/matrix-<environment>:
#   host-gcc, host-clang      GCC and Clang of this machine
#   <box>-gcc, <box>-clang    the same inside every distrobox container listed in NQQ_MATRIX_BOXES
# An environment whose compiler is missing is skipped.
#
# Usage:
#   tools/compiler-matrix.sh [-j <jobs>]
#   NQQ_MATRIX_BOXES="nqq-ubuntu nqq-fedora" tools/compiler-matrix.sh -j 4
#
# Exits with 1 if a build or a test failed. Warnings are reported, but do not fail the run.

set -u

declare -r REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
declare -r BOXES="${NQQ_MATRIX_BOXES:-}"
declare -i JOBS=4
declare -i FAILED=0
declare -a SUMMARY=()

usage()
{
    sed -n '3,15p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
}

# Runs a shell command on the host, or inside a distrobox container if a box name is given.
run_in()
{
    local -r box="$1"
    local -r command="$2"

    if [ "$box" = "host" ]; then
        bash -c "$command"
    else
        distrobox enter "$box" -- bash -c "$command"
    fi
}

# Configures, builds and tests one environment and adds a line to the summary.
run_environment()
{
    local -r box="$1"
    local -r cc="$2"
    local -r cxx="$3"
    local -r name="$box-$cc"
    local -r build_dir="build/matrix-$name"
    local -r log="$REPO_DIR/$build_dir.log"
    local -i warnings
    local result

    if ! run_in "$box" "command -v '$cxx'" > /dev/null 2>&1; then
        SUMMARY+=("$(printf '%-24s skipped (%s not found)' "$name" "$cxx")")
        return
    fi

    echo "=== $name"
    run_in "$box" "cd '$REPO_DIR' \
        && cmake -S . -B '$build_dir' -G Ninja -DCMAKE_BUILD_TYPE=Debug -DNQQ_BUILD_TESTS=ON \
            -DCMAKE_C_COMPILER='$cc' -DCMAKE_CXX_COMPILER='$cxx' \
        && cmake --build '$build_dir' -j $JOBS" > "$log" 2>&1
    local -ri build_status=$?

    warnings=$(grep -E '^[^ ]+:[0-9]+:[0-9]+: warning:' "$log" | grep -v '/src/ui/libs/' | sort -u | wc -l)

    if [ "$build_status" -ne 0 ]; then
        result="build failed, see $log"
        FAILED=1
    elif run_in "$box" "cd '$REPO_DIR' && ctest --test-dir '$build_dir' --output-on-failure" >> "$log" 2>&1; then
        result="tests passed"
    else
        result="tests failed, see $log"
        FAILED=1
    fi

    SUMMARY+=("$(printf '%-24s %3d warnings, %s' "$name" "$warnings" "$result")")
}

while getopts "j:h" option; do
    case "$option" in
        j) JOBS="$OPTARG" ;;
        h) usage; exit 0 ;;
        *) usage; exit 2 ;;
    esac
done

for box in host $BOXES; do
    run_environment "$box" gcc g++
    run_environment "$box" clang clang++
done

echo
printf '%s\n' "${SUMMARY[@]}"
exit "$FAILED"
