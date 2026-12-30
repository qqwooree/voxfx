#!/bin/bash
# builds the musical tests of Insong and sums up what failed:  tests/insong_try.sh <out dir>
cd "$(dirname "$0")/.."; T=build/InsongTest_artefacts/Release/InsongTest
cmake --build build --target InsongTest 2>&1 | grep -E "error|FAILED"
timeout 100 $T check > "$1/check.txt" 2>&1; echo "exit $?"
grep -v FAIL "$1/check.txt" | tail -22
grep FAIL "$1/check.txt" | sed 's/variant [0-9]*//; s/genre [0-9]//; s/pitch [0-9]*/pitch/; s/ [0-9]\.[0-9]*//' | cut -d: -f2- | sort | uniq -c | sort -rn | head -20
$T show "$1/offers"
