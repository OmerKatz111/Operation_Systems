#!/bin/bash

FS_FILE="fs.c"
TESTS=("test_mount.c" "test_unmount.c" "test_create.c" "test_create_overflow.c" "test_delete.c" "test_list.c" "test_read_write.c")

GREEN="\033[0;32m"
RED="\033[0;31m"
NC="\033[0m"

pass_count=0
fail_count=0

echo "Compiling and running OnlyFiles tests with prefixed logs..."

for TEST_FILE in "${TESTS[@]}"; do
    TEST_EXEC="${TEST_FILE%.c}"
    LOG_PREFIX="[$TEST_EXEC]"

    echo "--------------------------------------"
    echo "Compiling $TEST_FILE -> $TEST_EXEC"
    if ! gcc -Wall -Wextra -std=c99 "$FS_FILE" "$TEST_FILE" -o "$TEST_EXEC"; then
        echo -e "${RED}Compilation failed for $TEST_FILE${NC}"
        ((fail_count++))
        continue
    fi

    echo "Running $TEST_EXEC..."
    
    # Capture both output and return code safely
    OUTPUT=$(./"$TEST_EXEC" 2>&1)
    STATUS=$?

    # Prefix each line of output
    echo "$OUTPUT" | sed "s/^/$LOG_PREFIX /"

    if [ $STATUS -eq 0 ]; then
        echo -e "${GREEN}PASS${NC}: $TEST_FILE"
        ((pass_count++))
    else
        echo -e "${RED}FAIL${NC}: $TEST_FILE (exit code $STATUS)${NC}"
        ((fail_count++))
    fi
    echo
done

echo "======================================"
echo -e "Total Passed: ${GREEN}$pass_count${NC}"
echo -e "Total Failed: ${RED}$fail_count${NC}"
echo "======================================"

if [ "$fail_count" -eq 0 ]; then
    echo -e "${GREEN}All tests passed successfully!${NC}"
    exit 0
else
    echo -e "${RED}Some tests failed. Check logs above.${NC}"
    exit 1
fi
