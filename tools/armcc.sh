#!/bin/sh
# Run armcc (or armasm), hide warnings that come from the SDK's own headers and
# the /wide setting, and fail on any that come from our code. The compiler
# itself exits 0 on warnings.
set -u
log=$(mktemp)
"$@" > "$log" 2>&1
status=$?
ours=$(grep -v -e '^"/opt/3do-devkit/' -e '^"<command line>"' \
  -e ' warnings\{0,1\}, 0 errors' -e '^[[:space:]]*$' "$log")
rm -f "$log"
[ -z "$ours" ] || printf '%s\n' "$ours" >&2
[ "$status" -eq 0 ] || exit "$status"
[ -z "$ours" ] || { echo "armcc.sh: warnings are errors here" >&2; exit 1; }
