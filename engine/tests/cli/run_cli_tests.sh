#!/bin/sh
# CLI-1..3: golden session, invalid input handling, plain-gcc build.
# usage: run_cli_tests.sh <path-to-pitiq-binary> <engine-source-dir>
set -u
BIN="$1"
ENGINE="$2"
DIR="$ENGINE/tests/cli"
failures=0
SCRIPT="race laps 12; standings; pits VER; events heap; strategy VER stops 2 step 2; inspect sectors; inspect drivers; inspect bfs 0; sc; race laps 3; log 10; digest"
normalise() {
    # Execution times vary between machines and runs; everything else must match exactly.
    sed -E 's/, [0-9]+\.[0-9]+ ms$/, <time> ms/; s/[[:space:]]+$//'
}

# CLI-1: golden output for a fixed seed
"$BIN" --seed 2026 "$SCRIPT" | normalise > /tmp/pitiq_cli_actual.txt
if [ "${UPDATE_GOLDEN:-0}" = "1" ]; then
    cp /tmp/pitiq_cli_actual.txt "$DIR/golden_session.txt"
    echo "golden file updated"
fi
if diff -u "$DIR/golden_session.txt" /tmp/pitiq_cli_actual.txt > /tmp/pitiq_cli_diff.txt; then
    echo "CLI-1 golden session: PASS"
else
    echo "CLI-1 golden session: FAIL"; head -40 /tmp/pitiq_cli_diff.txt; failures=$((failures + 1))
fi

# CLI-2: invalid commands and options
out=$("$BIN" --seed 1 "fly to the moon; pits XYZ; inspect nothing")
case "$out" in
    *"Unknown command 'fly'"*"No driver with code 'XYZ'"*"inspect what?"*) echo "CLI-2 invalid commands: PASS" ;;
    *) echo "CLI-2 invalid commands: FAIL"; failures=$((failures + 1)) ;;
esac
"$BIN" --circuit nowhere > /dev/null 2>&1; code=$?
"$BIN" --bogus > /dev/null 2>&1; code2=$?
"$BIN" --laps 2 "standings" > /dev/null 2>&1; code3=$?
if [ "$code" -eq 2 ] && [ "$code2" -eq 2 ] && [ "$code3" -eq 1 ]; then
    echo "CLI-2 invalid options exit codes: PASS"
else
    echo "CLI-2 invalid options exit codes: FAIL ($code $code2 $code3)"; failures=$((failures + 1))
fi

# CLI-3: plain gcc build, no CMake, gives the same race
if gcc -std=c17 -O2 -Wall -Wextra -Wpedantic -I"$ENGINE/include" "$ENGINE"/src/*/*.c "$ENGINE"/cli/*.c -o /tmp/pitiq_plain_gcc 2> /tmp/pitiq_plain_build.txt; then
    a=$("$BIN" --seed 77 --circuit monaco "race end; digest" | tail -1)
    b=$(/tmp/pitiq_plain_gcc --seed 77 --circuit monaco "race end; digest" | tail -1)
    if [ "$a" = "$b" ]; then
        echo "CLI-3 plain gcc build: PASS"
    else
        echo "CLI-3 plain gcc build: FAIL (different race)"; failures=$((failures + 1))
    fi
else
    echo "CLI-3 plain gcc build: FAIL (did not compile)"; cat /tmp/pitiq_plain_build.txt; failures=$((failures + 1))
fi
exit $failures
