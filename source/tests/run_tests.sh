#!/bin/bash
# Run all tests and report pass/fail.
# Usage: ./tests/run_tests.sh [test_number]
#   No args  → run all tests
#   With arg → run only that test (e.g. ./tests/run_tests.sh 04)

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
DBSI="$PROJECT_DIR/dbsi"

if [ ! -x "$DBSI" ]; then
    echo "Error: dbsi not found. Run 'make' first."
    exit 1
fi

passed=0
failed=0
total=0

for input_file in "$SCRIPT_DIR"/*.in; do
    test_name="$(basename "$input_file" .in)"
    test_num="${test_name%%_*}"

    # If a specific test was requested, skip others
    if [ -n "$1" ] && [ "$test_num" != "$1" ]; then
        continue
    fi

    expected_file="$SCRIPT_DIR/${test_name}.expected"
    if [ ! -f "$expected_file" ]; then
        echo "SKIP $test_name (no .expected file)"
        continue
    fi

    total=$((total + 1))

    # Run dbsi from project dir so relative paths in test scripts work
    actual=$(cd "$PROJECT_DIR" && "$DBSI" < "$input_file" 2>/dev/null)

    # Strip the "> " prompt prefixes and "Command time:" lines + timing lines
    # (timing varies per run so we can't match it)
    clean_actual=$(echo "$actual" | sed 's/^> //' | grep -v '^Command time:$' | grep -v '^[0-9]\+ ms$')
    clean_expected=$(cat "$expected_file" | grep -v '^Command time:$' | grep -v '^[0-9]\+ ms$')

    if [ "$clean_actual" = "$clean_expected" ]; then
        echo "PASS $test_name"
        passed=$((passed + 1))
    else
        echo "FAIL $test_name"
        # Show diff
        diff <(echo "$clean_expected") <(echo "$clean_actual") | head -30
        echo "---"
        failed=$((failed + 1))
    fi
done

echo ""
echo "Results: $passed/$total passed, $failed failed"
exit $failed
