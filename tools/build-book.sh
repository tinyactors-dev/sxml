#!/bin/sh
# Render the book's XML into VitePress inputs. Use --check to verify them.
set -eu
cd "$(dirname "$0")/.."
sxml=${SXML:-"$PWD/build/release/apps/sxml"}
output=website/book
case ${1:-} in
    --check) check=true ;;
    '') check=false ;;
    *) echo "Usage: $0 [--check]" >&2; exit 2 ;;
esac
rendered=$(mktemp -d)
trap 'rm -rf "$rendered"' EXIT HUP INT TERM
pages=$("$sxml" xquery --context-item=docs/book/book.xml --method=text \
    --expression='string-join(//chapter/@id, codepoints-to-string(10))')
for page in $pages sidebar; do
    case $page in *[!a-z0-9-]*|'') echo "Invalid book page: $page" >&2; exit 1 ;; esac
    case $page in sidebar) suffix=json ;; *) suffix=md ;; esac
    "$sxml" transform --param="page=$page" --output="$rendered/$page.$suffix" \
        docs/book/markdown.xsl docs/book/book.xml
done
if "$check"; then
    diff -ru "$output" "$rendered"
else
    mkdir -p "$output"
    cp "$rendered/"* "$output/"
fi
