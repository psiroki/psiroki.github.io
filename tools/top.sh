#!/bin/sh
# Largest functions and data, from the linker map.
echo "largest:"
awk 'NR>1 && $4 ~ /:\(/ { print $3, $4 }' "$1" | while read -r hex name; do
  printf '%8d  %s\n' "0x$hex" "${name##*:}"; done | sort -rn | awk '!s[$0]++' | head -${2:-12}
