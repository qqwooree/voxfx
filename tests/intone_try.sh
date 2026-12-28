#!/bin/bash
# builds the musical tests of Intone and sums up what failed:  tests/intone_try.sh <out dir>
cd "$(dirname "$0")/.."; T=build/IntoneTest_artefacts/Release/IntoneTest
cmake --build build --target IntoneTest 2>&1 | grep -E "error|FAILED"
timeout 100 $T check > "$1/check.txt" 2>&1; echo "exit $?"
grep -v FAIL "$1/check.txt" | tail -22
grep FAIL "$1/check.txt" | sed 's/variant [0-9]*//; s/genre [0-9]//; s/pitch [0-9]*/pitch/; s/ [0-9]\.[0-9]*//' | cut -d: -f2- | sort | uniq -c | sort -rn | head -20
$T show "$1/offers"
