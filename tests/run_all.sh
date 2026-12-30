#!/bin/sh
# Runs every test in this folder that needs no Windows and no game.
# Run from the repository root: sh tests/run_all.sh
# Needs clang++, g++, python3, lua5.1 and the libtomcrypt, argparse and
# rapidjson submodules. A new test is picked up by the command in its first lines
set -u

commands="$(
  # The tests started by a .sh file have no compiler command of their own
  grep -hE '^// (clang\+\+|g\+\+) .*tests/' tests/*_test.cpp | sed 's|^// ||'
  grep -hE '^-- lua5\.1 tests/' tests/*_test.lua | sed 's|^-- ||'
  echo 'sh tests/launcher_fonts_test.sh'
  echo 'sh tests/password_gate_test.sh'
  echo 'sh tests/trust_test.sh'
  echo 'python3 -m unittest tests/test_share_content.py'
)"

# Each file has to be covered, so that a test can't be left out by accident
missing=0
for file in tests/*_test.cpp tests/*_test.lua tests/*_test.sh tests/test_*.py; do
  case "$commands" in *"$file"*) continue ;; esac
  grep -qsF "$file" tests/*_test.sh && continue
  echo "NOT RUN: $file has no command in its first lines"
  missing=1
done

echo "$commands" | {
  failed=0
  count=0
  while IFS= read -r command; do
    count=$((count + 1))
    if output="$(sh -c "$command" 2>&1 </dev/null)"; then
      echo "ok: $command"
    else
      failed=$((failed + 1))
      printf 'FAILED: %s\n%s\n' "$command" "$output"
    fi
  done
  echo "$count commands, $failed failed"
  [ "$failed" -eq 0 ]
} && [ "$missing" -eq 0 ]
