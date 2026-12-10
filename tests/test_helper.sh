#!/bin/sh
# Checks that the helper rejects every input outside its fixed vocabulary,
# and refuses to act when not root. Never run as root in CI.
set -u
H="$1"
fail=0
expect() { want=$1; shift; "$H" "$@" >/dev/null 2>&1; got=$?; if [ "$got" -ne "$want" ]; then echo "FAIL: '$*' exited $got, wanted $want"; fail=1; fi; }
expect 2
expect 2 free-memory
expect 2 free-memory 2
expect 2 free-memory 3 extra
expect 2 free-memory "3; rm -rf /"
expect 2 free-memory ../../etc/passwd
expect 2 drop-caches 3
expect 2 auto-free-memory
expect 2 auto-free-memory 2
expect 2 auto-free-memory 3 extra
expect 2 auto-free-memoryX 3
expect 2 --help
if [ "$(id -u)" -ne 0 ]; then
  expect 3 free-memory 1
  expect 3 free-memory 3
  expect 3 auto-free-memory 1
fi
exit $fail
