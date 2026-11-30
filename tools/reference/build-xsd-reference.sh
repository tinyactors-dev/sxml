#!/bin/sh
set -eu

root=$(cd "$(dirname "$0")/../.." && pwd)
sxml=${SXML:-"$root/build/release/apps/sxml"}
output="$root/website/reference/xsd-reference"
case "${1:-}" in
    ""|--check) ;;
    *) printf 'Usage: %s [--check]\n' "$0" >&2; exit 2 ;;
esac

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
"$sxml" xquery --allow-file-access \
    --param="editorial=$root/tools/reference/xsd-reference.xml" \
    --param="standards=$root/website/public/reference/standards/xsd-1.1" \
    --param="destination=$stage" "$root/tools/reference/xsd-reference.xq"

if [ "${1:-}" = --check ]; then
    diff -r "$output" "$stage"
else
    mkdir -p "$output"
    install -m 0644 "$stage"/* "$output/"
fi
