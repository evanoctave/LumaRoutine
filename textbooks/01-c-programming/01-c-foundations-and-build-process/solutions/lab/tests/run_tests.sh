#!/bin/sh
# tests/run_tests.sh - self-check for the chapter 1.01 lab. Do not edit.
#
# Run it with "make test" from the lab directory. It checks four things:
#   A  include/ticktime.h is self-contained and guarded
#   B  src/ticktime.c passes the unit tests in tests/test_ticktime.c
#   C  your Makefile builds build/ttool and makes the right incremental decisions
#   D  build/ttool reads and prints what lab.md specifies
#
# Every check prints "ok" or "FAIL". The exit status is 0 only when all checks pass.
# The script never edits your sources. It creates build/selfcheck/ and, for one check, a
# temporary file named "clean" that it removes again.

set -u

cd "$(dirname "$0")/.." || exit 2

CC=${CC:-cc}
MAKE_CMD=${MAKE:-make}
# Child makes must not inherit flags (-n, -q, -j ...) from the make that started this script.
unset MAKEFLAGS MFLAGS MAKELEVEL

# STRICT is expanded unquoted on purpose: it is a list of separate options.
STRICT="-std=c11 -Wall -Wextra -Wpedantic -Werror"
OUT=build/selfcheck
LOG=$OUT/log.txt

failures=0
checks=0

pass() {
    checks=$((checks + 1))
    printf '  ok    %s\n' "$1"
}

fail() {
    checks=$((checks + 1))
    failures=$((failures + 1))
    printf '  FAIL  %s\n' "$1"
    if [ -n "${2:-}" ]; then
        printf '        %s\n' "$2"
    fi
}

# Show the first lines of the log of the command that just failed.
show_log() {
    if [ -s "$LOG" ]; then
        sed -e 's/^/        | /' "$LOG" | head -n 12
    fi
}

# find_utest: print the directory that contains utest.h, searching upward from here.
find_utest() {
    if [ -n "${UTEST_DIR:-}" ]; then
        printf '%s\n' "$UTEST_DIR"
        return 0
    fi
    dir=$(pwd)
    while [ "$dir" != "/" ]; do
        candidate="$dir/reusable-libraries/c/test-framework"
        if [ -f "$candidate/utest.h" ]; then
            printf '%s\n' "$candidate"
            return 0
        fi
        dir=$(dirname "$dir")
    done
    return 1
}

# line_with FILE WORD...: succeeds if one single line of FILE contains every WORD.
line_with() {
    lw_file=$1
    shift
    lw_lines=$(cat "$lw_file")
    for lw_word in "$@"; do
        lw_lines=$(printf '%s\n' "$lw_lines" | grep -F -e "$lw_word")
        if [ -z "$lw_lines" ]; then
            return 1
        fi
    done
    return 0
}

# run_tool INPUT: run build/ttool with INPUT on stdin; sets tool_status, writes
# $OUT/stdout.txt and $OUT/stderr.txt.
run_tool() {
    printf '%s' "$1" | ./build/ttool > "$OUT/stdout.txt" 2> "$OUT/stderr.txt"
    tool_status=$?
}

# expect_tool NAME INPUT EXPECTED_STDOUT EXPECTED_STATUS
expect_tool() {
    if [ ! -x build/ttool ]; then
        fail "$1" "build/ttool does not exist"
        return
    fi
    run_tool "$2"
    printf '%s' "$3" > "$OUT/expected.txt"
    if [ "$tool_status" -ne "$4" ]; then
        fail "$1" "exit status $tool_status, expected $4"
    elif ! cmp -s "$OUT/expected.txt" "$OUT/stdout.txt"; then
        fail "$1" "standard output differs (expected, then actual):"
        sed -e 's/^/        | /' "$OUT/expected.txt"
        sed -e 's/^/        > /' "$OUT/stdout.txt"
    elif [ "$4" -ne 0 ] && [ ! -s "$OUT/stderr.txt" ]; then
        fail "$1" "failed correctly but printed no message on standard error"
    else
        pass "$1"
    fi
}

mkdir -p "$OUT"

# ------------------------------------------------------------------ A: the header
echo "[A] include/ticktime.h"
# shellcheck disable=SC2086
if $CC $STRICT -Iinclude -fsyntax-only tests/test_header.c > "$LOG" 2>&1; then
    pass "A1 header is self-contained and can be included twice"
else
    fail "A1 header is self-contained and can be included twice"
    show_log
fi

# ------------------------------------------------------------------ B: the library
echo "[B] src/ticktime.c (unit tests)"
if utest_dir=$(find_utest); then
    # shellcheck disable=SC2086
    if $CC $STRICT -Iinclude -I"$utest_dir" tests/test_ticktime.c src/ticktime.c \
        -o "$OUT/test_ticktime" > "$LOG" 2>&1; then
        pass "B1 library and unit tests compile with the strict flags"
        if "$OUT/test_ticktime" > "$LOG" 2>&1; then
            pass "B2 unit tests pass ($(tail -n 1 "$LOG"))"
        else
            fail "B2 unit tests pass"
            grep -e 'FAIL' "$LOG" | sed -e 's/^/        | /' | head -n 12
        fi
    else
        fail "B1 library and unit tests compile with the strict flags"
        show_log
        fail "B2 unit tests pass" "not run: the test program did not build"
    fi
else
    fail "B1 library and unit tests compile with the strict flags" \
        "utest.h not found: run inside the repository or set UTEST_DIR=/path/to/test-framework"
    fail "B2 unit tests pass" "not run"
fi

# ------------------------------------------------------------------ C: the Makefile
echo "[C] Makefile"
$MAKE_CMD clean > /dev/null 2>&1 # start from nothing built; judged properly in C8
mkdir -p "$OUT"

# Nothing is built now, so "make -n all" prints every command of a full build.
$MAKE_CMD -n all > "$OUT/plan.txt" 2>&1
if line_with "$OUT/plan.txt" main.c -c -std=c11 -Wall -Wextra -Wpedantic -Werror &&
    line_with "$OUT/plan.txt" ticktime.c -c -std=c11 -Wall -Wextra -Wpedantic -Werror; then
    pass "C1 every source is compiled separately (-c) with the strict flag set"
else
    fail "C1 every source is compiled separately (-c) with the strict flag set" \
        "'make -n all' shows no compile command with -c -std=c11 -Wall -Wextra -Wpedantic -Werror"
fi

$MAKE_CMD -n CC=fake-cc all > "$OUT/plan.txt" 2>&1
if line_with "$OUT/plan.txt" fake-cc main.c && line_with "$OUT/plan.txt" fake-cc ticktime.c &&
    line_with "$OUT/plan.txt" fake-cc ttool; then
    pass "C2 the compiler is taken from \$(CC) for compiling and linking"
else
    fail "C2 the compiler is taken from \$(CC) for compiling and linking" \
        "'make -n CC=fake-cc all' must use fake-cc in every compile and link command"
fi

$MAKE_CMD -n SAN=1 all > "$OUT/plan.txt" 2>&1
if line_with "$OUT/plan.txt" main.c -fsanitize=address,undefined &&
    line_with "$OUT/plan.txt" ticktime.c -fsanitize=address,undefined &&
    line_with "$OUT/plan.txt" ttool -o -fsanitize=address,undefined; then
    pass "C3 'make SAN=1' adds -fsanitize=address,undefined to compiling and linking"
else
    fail "C3 'make SAN=1' adds -fsanitize=address,undefined to compiling and linking"
fi

if $MAKE_CMD CC="$CC" all > "$LOG" 2>&1 && [ -x build/ttool ]; then
    pass "C4 'make all' builds build/ttool"
    built=yes
else
    fail "C4 'make all' builds build/ttool"
    show_log
    built=no
fi

if [ "$built" = yes ]; then
    if $MAKE_CMD -q CC="$CC" all > /dev/null 2>&1; then
        pass "C5 a second 'make' has nothing to do"
    else
        fail "C5 a second 'make' has nothing to do" \
            "'make -q all' reports work to do immediately after a successful build"
    fi

    # -W FILE: plan as if FILE had just been modified, without touching it.
    $MAKE_CMD -n -W include/ticktime.h CC="$CC" all > "$OUT/plan.txt" 2>&1
    if line_with "$OUT/plan.txt" -c main.c && line_with "$OUT/plan.txt" -c ticktime.c; then
        pass "C6 editing include/ticktime.h recompiles both sources"
    else
        fail "C6 editing include/ticktime.h recompiles both sources" \
            "'make -n -W include/ticktime.h all' does not recompile main.c and ticktime.c"
    fi

    $MAKE_CMD -n -W src/main.c CC="$CC" all > "$OUT/plan.txt" 2>&1
    if line_with "$OUT/plan.txt" -c main.c && line_with "$OUT/plan.txt" ttool -o &&
        ! line_with "$OUT/plan.txt" -c ticktime.c; then
        pass "C7 editing src/main.c recompiles only main.c, then relinks"
    else
        fail "C7 editing src/main.c recompiles only main.c, then relinks" \
            "'make -n -W src/main.c all' must compile main.c, not ticktime.c, and link ttool"
    fi

    # A FILE called "clean" must not stop "make clean" from running its recipe (.PHONY).
    trap 'rm -f clean' EXIT
    : > clean
    if $MAKE_CMD clean > "$LOG" 2>&1 && [ ! -e build/ttool ] &&
        [ -z "$(find . -name '*.o')" ]; then
        pass "C8 'make clean' is phony and removes the program and every object file"
    else
        fail "C8 'make clean' is phony and removes the program and every object file"
        show_log
    fi
    rm -f clean
    mkdir -p "$OUT"
    $MAKE_CMD CC="$CC" all > /dev/null 2>&1 # rebuild for part D
else
    fail "C5 a second 'make' has nothing to do" "not checked: the build failed"
    fail "C6 editing include/ticktime.h recompiles both sources" "not checked: the build failed"
    fail "C7 editing src/main.c recompiles only main.c, then relinks" "not checked: the build failed"
    fail "C8 'make clean' is phony and removes the program and every object file" \
        "not checked: the build failed"
fi

# ------------------------------------------------------------------ D: the program
echo "[D] build/ttool"
expect_tool "D1 one pair" \
    '360000 100
' \
    '360000 ticks at 100 Hz = 0d 01:00:00.000
' 0

expect_tool "D2 several pairs, 64-bit tick counts, zero padding" \
    '4294967296 1000
18446744073709551615 1
1 3
123456789 32768
' \
    '4294967296 ticks at 1000 Hz = 49d 17:02:47.296
18446744073709551615 ticks at 1 Hz = 213503982334601d 07:00:15.000
1 ticks at 3 Hz = 0d 00:00:00.333
123456789 ticks at 32768 Hz = 0d 01:02:47.602
' 0

expect_tool "D3 numbers may be separated by any white space" \
    '   86400000
1000 90061001	1000' \
    '86400000 ticks at 1000 Hz = 1d 00:00:00.000
90061001 ticks at 1000 Hz = 1d 01:01:01.001
' 0

expect_tool "D4 empty input prints nothing and succeeds" '' '' 0

expect_tool "D5 text that is not a number: message on stderr, exit status 1" \
    '1000 100
12 abc
' \
    '1000 ticks at 100 Hz = 0d 00:00:10.000
' 1

expect_tool "D6 incomplete pair at end of input: exit status 1" \
    '500 10
7
' \
    '500 ticks at 10 Hz = 0d 00:00:50.000
' 1

expect_tool "D7 tick rate 0 is rejected: exit status 1" \
    '5 0
' '' 1

# ------------------------------------------------------------------ result
echo
if [ "$failures" -eq 0 ]; then
    echo "RESULT: all $checks checks passed"
    exit 0
fi
echo "RESULT: $failures of $checks checks FAILED"
exit 1
