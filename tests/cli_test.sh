#!/bin/sh
# Golden test for the logsift binary. Runs it with the arguments in tests/golden/cli/<name>.args,
# one per line, and compares its stdout, stderr and exit code with <name>.expected byte for byte.
# Set LOGSIFT_UPDATE_GOLDEN=1 to rewrite <name>.expected with the current output instead.
# Usage, from the repo root: sh tests/cli_test.sh <path to logsift> <name>
binary=$1
golden=tests/golden/cli/$2

# One argument per line, so a query needs no shell quoting. An empty line is an empty argument.
set --
while IFS= read -r arg || [ -n "$arg" ]; do
  set -- "$@" "$arg"
done < "$golden.args"

actual=$(mktemp) || exit 2
trap 'rm -f "$actual" "$actual.out" "$actual.err"' EXIT
"$binary" "$@" > "$actual.out" 2> "$actual.err"
code=$?
{ echo "stdout:"; cat "$actual.out"; echo "stderr:"; cat "$actual.err"; echo "exit: $code"; } > "$actual"

if [ "$LOGSIFT_UPDATE_GOLDEN" = 1 ]; then
  cp "$actual" "$golden.expected"
  exit 0
fi
diff -u "$golden.expected" "$actual"
