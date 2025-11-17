#!/bin/bash
set -e

RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m'

print_status() {
  echo -e "${GREEN}[PASS]${NC} $1"
}

print_error() {
  echo -e "${RED}[FAIL]${NC} $1"
  exit 1
}

#run the build script
./build.sh || print_error "Build failed"

echo "Build Completed, Starting Tests."

#uppercaser + logger
EXPECTED="[logger] HELLO"
ACTUAL=$(echo -e "hello\n<END>" | ./output/analyzer 10 uppercaser logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "uppercaser + logger"
else
  print_error "uppercaser + logger (Expected '$EXPECTED', got '$ACTUAL')"
fi

#empty input string
EXPECTED="[logger]"
ACTUAL=$(echo -e "\n<END>" | ./output/analyzer 10 logger | grep -o "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "empty input"
else
  print_error "empty input (Expected '$EXPECTED', got '$ACTUAL')"
fi

#flipper after uppercaser
EXPECTED="[logger] OLLEH"
ACTUAL=$(echo -e "hello\n<END>" | ./output/analyzer 10 uppercaser flipper logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "uppercaser + flipper + logger"
else
  print_error "uppercaser + flipper + logger (Expected '$EXPECTED', got '$ACTUAL')"
fi

#repeated plugin
EXPECTED="[logger] HELLO"
ACTUAL=$(echo -e "hello\n<END>" | ./output/analyzer 10 uppercaser uppercaser logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "uppercaser used twice"
else
  print_error "uppercaser used twice (Expected '$EXPECTED', got '$ACTUAL')"
fi

#invidual tests
echo -e "ab\n<END>" | ./output/analyzer 10 rotator logger > /dev/null && print_status "rotator plugin runs" || print_error "rotator plugin failed"
echo -e "hi\n<END>" | ./output/analyzer 10 expander logger > /dev/null && print_status "expander plugin runs" || print_error "expander plugin failed"
echo -e "hi\n<END>" | ./output/analyzer 10 flipper logger > /dev/null && print_status "flipper plugin runs" || print_error "flipper plugin failed"
echo -e "hi\n<END>" | ./output/analyzer 10 typewriter logger > /dev/null && print_status "typewriter plugin runs" || print_error "typewriter plugin failed"

#stress test
echo -e "abc\n<END>" | ./output/analyzer 10 uppercaser rotator logger flipper expander typewriter > /dev/null && print_status "full chain runs" || print_error "full chain failed"

echo -e "longstring\n<END>" | ./output/analyzer 1 uppercaser typewriter > /dev/null && print_status "blocking with queue_size=1" || print_error "blocking logic failed"

#stdout ordering
OUTPUT=$(echo -e "test\n<END>" | ./output/analyzer 10 typewriter logger)
TYPEWRITER_LINE=$(echo "$OUTPUT" | grep -n "\[typewriter\]" | cut -d: -f1)
LOGGER_LINE=$(echo "$OUTPUT" | grep -n "\[logger\]" | cut -d: -f1)
if [ "$LOGGER_LINE" -gt "$TYPEWRITER_LINE" ]; then
  print_status "stdout: typewriter before logger"
else
  print_error "stdout ordering failed: logger before typewriter"
fi

#negative tests
./output/analyzer 10 badplugin logger &> /dev/null && print_error "bad plugin should fail" || print_status "bad plugin rejected"

./output/analyzer &> /dev/null && print_error "missing args should fail" || print_status "missing args rejected"

#test hang
set +e
timeout 2s ./output/analyzer 10 logger < <(yes "hello") &> /dev/null
CODE=$?
set -e

if [ "$CODE" -eq 124 ]; then
  print_status "Hang on EOF"
else
  print_error "Hang on EOF: Program exited instead of blocking"
fi

#run from output
EXPECTED="[logger] HELLO"
ACTUAL=$(cd ./output && echo -e "hello\n<END>" | ./analyzer 10 uppercaser logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "Run from ./output dir"
else
  print_error "Run from ./output dir (Expected '$EXPECTED', got '$ACTUAL')"
fi

#multi instance
EXPECTED="[logger] AB"
ACTUAL=$(echo -e "aB\n<END>" | ./output/analyzer 10 rotator uppercaser rotator logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "Advanced multi-instance (rotator -> uppercaser -> rotator)"
else
  print_error "Advanced multi-instance (Expected '$EXPECTED', got '$ACTUAL')"
fi

#long input line
LONG_INPUT=$(head -c 1000 </dev/zero | tr '\0' A)
COUNT=$(echo -e "$LONG_INPUT\n<END>" | ./output/analyzer 10 uppercaser logger | grep "\[logger\]" | sed 's/^\[logger\] //' | tr -d '\n' | wc -c)

if [ "$COUNT" -ge 1000 ]; then
  print_status "long input line"
else
  print_error "long input line (Expected ≥1000 characters, got $COUNT)"
fi

#no plugin
./output/analyzer 10 &> /dev/null && print_error "empty plugin list should fail" || print_status "empty plugin list rejected"

#whitespace input
EXPECTED="[logger]    "
ACTUAL=$(echo -e "   \n<END>" | ./output/analyzer 10 logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "whitespace input"
else
  print_error "whitespace input (Expected '$EXPECTED', got '$ACTUAL')"
fi

#leading withespace, expected 3 spaces before and two after because 1 of the spaces is belong to the logger, "[logger]_"
EXPECTED="[logger]   HELLO  "
ACTUAL=$(echo -e "  hello  \n<END>" | ./output/analyzer 10 uppercaser logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "preserve whitespace"
else
  print_error "preserve whitespace (Expected '$EXPECTED', got '$ACTUAL')"
fi

#stress test with many instances
EXPECTED="[logger] TEST"
ACTUAL=$(echo -e "test\n<END>" | ./output/analyzer 5 uppercaser logger logger logger logger | grep "\[logger\]" | tail -1)
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "many logger instances"
else
  print_error "many instances (Expected '$EXPECTED', got '$ACTUAL')"
fi

#test invalid queue size
./output/analyzer 0 logger &> /dev/null && print_error "zero queue size should fail" || print_status "zero queue size rejected"

./output/analyzer -1 logger &> /dev/null && print_error "negative queue size should fail" || print_status "negative queue size rejected"

#test with queue size 1 (potential deadlock)
EXPECTED="[logger] 3ITEM"
ACTUAL=$(echo -e "item1\nitem2\nitem3\n<END>" | timeout 10s ./output/analyzer 1 uppercaser rotator logger | grep "\[logger\]" | tail -1)
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "queue size 1 works"
else
  print_error "queue size 1 (Expected '$EXPECTED', got '$ACTUAL')"
fi

#test very large queue size
echo -e "test\n<END>" | ./output/analyzer 50000 logger > /dev/null && print_status "large queue size" || print_error "large queue failed"

#test very large input
BIG_STRING=$(head -c 1000 </dev/zero | tr '\0' X)
EXPECTED="[logger] $(echo "$BIG_STRING" | tr 'x' 'X')"
ACTUAL=$(echo -e "$BIG_STRING\n<END>" | ./output/analyzer 5 uppercaser logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "very large input"
else
  print_error "large input failed"
fi

#test huge input beyond buffer
HUGE_STRING=$(head -c 3000 </dev/zero | tr '\0' Y)
OUTPUT=$(echo -e "$HUGE_STRING\n<END>" | ./output/analyzer 5 uppercaser logger 2>&1)
if echo "$OUTPUT" | grep -q "Input line too long"; then
  print_status "oversized input properly rejected"
else
  print_error "oversized input should be rejected with error message"
fi

#test special characters
EXPECTED="[logger] !@#\$%^&*()"
ACTUAL=$(echo -e "!@#\$%^&*()\n<END>" | ./output/analyzer 5 logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "special characters"
else
  print_error "special chars (Expected '$EXPECTED', got '$ACTUAL')"
fi

#test all plugins together
EXPECTED="[logger] N I T S E T G"
ACTUAL=$(echo -e "testing\n<END>" | ./output/analyzer 3 uppercaser rotator flipper expander logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "all plugins combined"
else
  print_error "all plugins (Expected '$EXPECTED', got '$ACTUAL')"
fi

#test typewriter with timeout
timeout 10s bash -c 'echo -e "slow\n<END>" | ./output/analyzer 3 typewriter logger > /dev/null' && print_status "typewriter timeout test" || print_error "typewriter test failed"

#test different plugin order
EXPECTED="[logger] RORDE"
ACTUAL=$(echo -e "order\n<END>" | ./output/analyzer 5 uppercaser rotator logger | grep "\[logger\]")
if [ "$ACTUAL" == "$EXPECTED" ]; then
  print_status "plugin order variation"
else
  print_error "plugin order (Expected '$EXPECTED', got '$ACTUAL')"
fi

#test rapid execution
for i in {1..20}; do
  echo -e "rapid$i\n<END>" | ./output/analyzer 3 logger > /dev/null || print_error "rapid test $i failed"
done
print_status "rapid execution test"

#test multiple lines
for i in {1..50}; do echo "line$i"; done | { cat; echo "<END>"; } | timeout 15s ./output/analyzer 5 logger > /dev/null && print_status "many input lines" || print_error "many lines failed"

#cleanup check after temp files
echo -e "temp\n<END>" | ./output/analyzer 5 uppercaser uppercaser logger > /dev/null
ls *.so 2>/dev/null | grep instance && print_error "temp files not cleaned" || print_status "temp file cleanup"

#shutdown message
OUTPUT=$(echo -e "abc\n<END>" | ./output/analyzer 10 logger)
echo "$OUTPUT" | grep -q "Pipeline shutdown complete" && print_status "shutdown message" || print_error "missing shutdown message"