#!/bin/sh
# Generate the website reference against the complete C17 public header surface
# and (when Swift + libsxml_host.a are available) the Swift compiler symbol graph.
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

swift_graph=""
host_lib_dir="${SXML_HOST_LIBRARY_PATH:-}"
if [ -z "$host_lib_dir" ]; then
    for candidate in \
        "$root/build/release/bindings/swift/lib" \
        "$root/build/dev/bindings/swift/lib"; do
        if [ -f "$candidate/libsxml_host.a" ]; then
            host_lib_dir="$candidate"
            break
        fi
    done
fi
if [ -n "$host_lib_dir" ] && [ -f "$host_lib_dir/libsxml_host.a" ] && command -v swift >/dev/null 2>&1; then
    SXML_HOST_LIBRARY_PATH="$host_lib_dir" \
        swift package --package-path bindings/swift --scratch-path "$working/swift-build" \
        dump-symbol-graph --minimum-access-level public >/dev/null
    if [ -f "$working/swift-build/out/symbolgraph/Sxml.symbols.json" ]; then
        swift_graph="$working/swift-build/out/symbolgraph/Sxml.symbols.json"
    fi
fi

SXML_SITE_COMMIT=${SXML_SITE_COMMIT:-$(git rev-parse HEAD)} \
    node website/scripts/documentation/build.mjs "$working/public.json" "$swift_graph"
