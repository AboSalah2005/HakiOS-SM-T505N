#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .local/tests
cc=${CC:-clang}
tests=0
run() {
    local exe=".local/tests/$(basename "$1" .c)"
    "$cc" -O2 -pthread -I.local/include "$@" -o "$exe"
    "$exe"
    tests=$((tests+1))
}
for test in src/gpu/test_a610*.c; do
    run "$test" src/gpu/a610_*.c
done
for test in src/touch/test.c src/touch/budget_test.c src/touch/strategy_test.c src/loader/test31.c src/ui/test-gta4l-lsram.c; do
    run "$test"
done
if [[ -f .local/include/ntfw.h ]]; then
    run src/touch/protocol_test.c
else
    echo "SKIP protocol_test.c (private Novatek firmware required)"
fi
echo "Passed $tests host tests"
