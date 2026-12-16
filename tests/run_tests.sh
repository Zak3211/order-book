#!/usr/bin/env bash
# Runs each <name>.in in a directory through the binary and compares stdout with <name>.out.
# Usage: tests/run_tests.sh <binary> <test-dir> [timeout-seconds] [--quiet]
# --quiet hides the diff and the program's stderr (used for hidden tests).
set -u

bin=$1
dir=$2
limit=${3:-5}
quiet=${4:-}

if [[ ! -x $bin ]]; then echo "no binary at $bin (run make first)" >&2; exit 2; fi
if [[ ! -d $dir ]]; then echo "no test directory at $dir" >&2; exit 2; fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

pass=0
fail=0
shopt -s nullglob
for input in "$dir"/*.in; do
  name=$(basename "$input" .in)
  expected=${input%.in}.out
  actual=$tmp/$name.out
  errors=$tmp/$name.err

  timeout "$limit" "$bin" < "$input" > "$actual" 2> "$errors"
  status=$?

  if (( status == 124 )); then
    echo "FAIL $name: timed out after ${limit}s"
  elif (( status != 0 )); then
    echo "FAIL $name: exit code $status (crash or sanitizer error)"
    [[ $quiet == --quiet ]] || head -n 30 "$errors"
  elif ! cmp -s "$expected" "$actual"; then
    echo "FAIL $name: wrong output"
    [[ $quiet == --quiet ]] || diff "$expected" "$actual" | head -n 30
  else
    echo "ok   $name"
    pass=$((pass + 1))
    continue
  fi
  fail=$((fail + 1))
done

echo "$pass passed, $fail failed"
(( fail == 0 ))
