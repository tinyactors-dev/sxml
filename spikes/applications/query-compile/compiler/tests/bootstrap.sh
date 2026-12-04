#!/usr/bin/env bash
# Exercise the public command with a tool path containing no Python executable.
set -euo pipefail
here=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin" "$work/input"
export SXML=$(realpath "$(command -v "${SXML:-$here/build/sxml/apps/sxml}")")
export ZIG=$(realpath "$(command -v "${ZIG:-zig}")")
export CC=$(command -v "${CC:-cc}")
export AR=$(command -v "${AR:-ar}")
for tool in bash sh dirname realpath mktemp rm mkdir cat cp mv as ld node ln make cc; do
    ln -s "$(command -v "$tool")" "$work/bin/$tool"
done
export PATH=$work/bin
if command -v python || command -v python3; then exit 1; fi
cat > "$work/input/app.xml" <<'XML'
<application><interface entry="combine"><function name="combine" params="array:u32" result="u32"/></interface><query source="combine.xqm"/></application>
XML
cat > "$work/input/combine.xqm" <<'XQ'
module namespace m="urn:holdout";
declare function m:combine($a as array(*)) as xs:integer {
  if (array:size($a) eq 0) then 7 else ($a(1) * 3 + array:size($a))
};
XQ
"$here/sxml" compile "$work/input" --target all --emit-ir --out "$work/out"
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '[[],[9],[0,2,7]]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '[7,28,3]' ]]
# The compiler must consume the supplied source on every build.
cat > "$work/input/combine.xqm" <<'XQ'
module namespace m="urn:holdout";
declare function m:combine($a as array(*)) as xs:integer { 11 + array:size($a) };
XQ
"$here/sxml" compile "$work/input" --target all --out "$work/out"
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '[[],[9],[0,2,7]]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '[11,12,14]' ]]
echo 'Both source versions passed on C, standalone JavaScript and Wasm with Python absent from PATH.'
