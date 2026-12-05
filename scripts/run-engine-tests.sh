#!/bin/sh
# Builds and runs every C test: plain gcc, plain clang, ASan+UBSan gcc, ASan+UBSan clang.
# Saves all output under reports/tests/<UTC date>/. Exit status is non-zero if any run fails.
set -u
cd "$(dirname "$0")/.."
OUT="reports/tests/$(date -u +%Y-%m-%d)"
mkdir -p "$OUT"
status=0
for config in "gcc OFF" "clang OFF" "gcc ON" "clang ON"; do
    set -- $config
    name="build-test-$1-san$2"
    cmake -S engine -B "$name" -DCMAKE_C_COMPILER="$1" -DPITIQ_SANITIZE="$2" -DCMAKE_BUILD_TYPE=Debug > /dev/null
    if ! cmake --build "$name" -j4 > "$OUT/build-$1-sanitize-$2.txt" 2>&1; then
        echo "BUILD FAILED: $1 sanitize=$2"; status=1; continue
    fi
    (cd "$name" && ctest --output-on-failure -V) > "$OUT/ctest-$1-sanitize-$2.txt" 2>&1 || status=1
    printf '%-6s sanitize=%-3s %s\n' "$1" "$2" "$(grep -E 'tests passed' "$OUT/ctest-$1-sanitize-$2.txt")"
done
grep -h -o -E '[0-9]+ Tests [0-9]+ Failures' "$OUT"/ctest-gcc-sanitize-OFF.txt | awk '{t+=$1; f+=$3} END {print "Unity test cases (gcc, plain):", t, "run,", f, "failures"}'
exit $status
