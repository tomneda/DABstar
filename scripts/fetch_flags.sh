#!/usr/bin/env bash
# Downloads the country flags (public domain, from https://flagpedia.net via https://flagcdn.com) of all ISO codes
# used in src/base/support/itu_regions.cpp to res/flags/ and prints the matching entries for resources.qrc.
# Usage (from the repository root): scripts/fetch_flags.sh
set -euo pipefail

readonly SIZE="32x24"
readonly SRC_FILE="src/base/support/itu_regions.cpp"
readonly DST_DIR="res/flags"

mkdir -p "${DST_DIR}"

codes=$(grep -oE 'SRawEntry\{[^}]*\}' "${SRC_FILE}" | sed -E 's/.*0x..,[^"]*"[^"]*",[[:space:]]*"([a-z]*)".*/\1/' | grep -E '^[a-z]{2}$' | sort -u)

for code in ${codes}; do
  if [[ ! -f "${DST_DIR}/${code}.png" ]]; then
    curl -sSf -o "${DST_DIR}/${code}.png" "https://flagcdn.com/${SIZE}/${code}.png"
  fi
done

echo "Entries for resources.qrc:"
for code in ${codes}; do
  echo "    <file>${DST_DIR}/${code}.png</file>"
done
