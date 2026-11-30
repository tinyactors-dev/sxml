#!/bin/sh
set -eu

root=$(cd "$(dirname "$0")/../.." && pwd)
sxml=${SXML:-"$root/build/release/apps/sxml"}
case "${1:-}" in
    ""|--check) ;;
    *) printf 'Usage: %s [--check]\n' "$0" >&2; exit 2 ;;
esac

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
mkdir "$stage/xpath-reference" "$stage/xslt-reference"
"$sxml" xquery --allow-file-access --param="root=$root" --param="out=$stage" \
    "$root/tools/reference/language-reference.xq"

for language in xpath xslt; do
    destination="$root/website/reference/$language-reference"
    if [ "${1:-}" = --check ]; then
        diff -r "$destination" "$stage/$language-reference"
    else
        mkdir -p "$destination"
        install -m 0644 "$stage/$language-reference/"* "$destination/"
    fi
done
