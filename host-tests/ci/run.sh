#!/bin/bash
# Check Git dependency pins for clean PlatformIO builds.
set -uo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
checks=0
failed=0

# Every git dependency must be pinned by its FULL commit id.
#
# A short SHA resolves against a warm cache, because the object is already on
# disk, and fails on a cold clone with `fatal: couldn't find remote ref
# 8323320` -- a fetch takes a ref or a full commit id, never an abbreviation.
# So it passes every local build and breaks CI alone, which is the one failure
# mode nothing else here can see. It cost a red xteink that was blamed on
# upstream for hours.
# Same floor as everywhere else in this file: no .ini files found means this
# loop asserted nothing, and said so by staying silent.
inis=0
for ini in "$HERE/../.."/platformio*.ini; do
  [ -f "$ini" ] || continue
  inis=$((inis + 1))
  while IFS= read -r pin; do
    checks=$((checks + 1))
    if [ "${#pin}" -eq 40 ]; then
      :
    else
      failed=$((failed + 1))
      echo "FAIL ci  $(basename "$ini"): git pin '#$pin' is ${#pin} chars, not a full 40-character commit id; it will fail on a cold clone"
    fi
  done < <(grep -oE '^[^;#]*=(https?|git)://[^ ]*#[0-9a-f]+' "$ini" | sed 's/.*#//')
done
checks=$((checks + 1))
if [ "$inis" -eq 0 ]; then
  failed=$((failed + 1))
  echo "FAIL ci  no platformio*.ini found, so the git-pin check examined nothing"
fi

echo "$checks checks, $failed failed"
[ "$failed" -eq 0 ]
