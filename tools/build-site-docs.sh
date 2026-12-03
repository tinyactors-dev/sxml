#!/bin/sh
# Generate the website reference against the complete C17 public header surface.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
working=$(mktemp -d)
trap 'rm -rf "$working"' EXIT
for header in include/sxml/*.h; do
    printf '#include "sxml/%s"\n' "${header##*/}"
done >"$working/public.c"
"${CLANG:-clang}" -std=c17 -Iinclude -DSXML_SHARED -fparse-all-comments \
    -fsyntax-only -Xclang -ast-dump=json "$working/public.c" >"$working/public.json"
SXML_SITE_COMMIT=${SXML_SITE_COMMIT:-$(git rev-parse HEAD)} \
    node website/scripts/documentation/build.mjs "$working/public.json"
