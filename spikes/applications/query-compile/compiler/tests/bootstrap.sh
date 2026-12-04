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
for tool in bash sh dirname realpath mktemp rm mkdir cat cp mv as ld node ln make cc base64; do
    ln -s "$(command -v "$tool")" "$work/bin/$tool"
done
export PATH=$work/bin
if command -v python || command -v python3; then exit 1; fi
cat > "$work/input/app.xml" <<'XML'
<application><interface entry="combine"><function name="combine" params="array:u32" result="u32"/></interface><query source="combine.xqm"/></application>
XML
cat > "$work/input/combine.xqm" <<'XQ'
module namespace m="urn:holdout";
declare function m:combine($a as array(xs:integer)) as xs:integer {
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
# Also exercise the native checked query IR and its XQuery lowering without Python.
cat > "$work/input/app.xml" <<'XML'
<application><interface entry="run">
  <record name="Request"><field name="key" type="string"/></record>
  <record name="Reply"><field name="name" type="string"/><field name="out" type="array:string"/></record>
  <function name="run" params="Request" result="Reply"/>
</interface><query source="main.xq"/></application>
XML
cat > "$work/input/main.xq" <<'XQ'
declare variable $input as map(xs:string,xs:string) external;
declare function local:label($s as xs:string) as xs:string { concat('x', '&amp;', $s) };
let $key := $input?key
return map { 'out': [$key, $key], 'name': if (string-length($key) gt 1) then local:label($key) else $key }
XQ
"$here/sxml" compile "$work/input" --frontend checked --target all --emit-ir --out "$work/out"
[[ -s $work/out/semantic.xml ]]
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '[{"key":"x"},{"key":"Δ😀"}]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '[{"name":"x","out":["x","x"]},{"name":"x&Δ😀","out":["Δ😀","Δ😀"]}]' ]]
cat > "$work/input/main.xq" <<'XQ'
declare variable $input as xs:integer external;
$input
XQ
if "$here/sxml" compile "$work/input" --target js --out "$work/out" 2>"$work/error"; then exit 1; fi
[[ $(<"$work/error") = *'compatible external input'* ]]
for maptype in 'map(xs:string,xs:boolean)' 'map(xs:integer,xs:string)'; do
    printf 'declare variable $input as %s external; $input' "$maptype" > "$work/input/main.xq"
    if "$here/sxml" compile "$work/input" --target js --out "$work/out" 2>"$work/error"; then exit 1; fi
    [[ $(<"$work/error") = *'compatible external input'* ]]
done
echo 'Checked main query passed all targets and rejected an incompatible input layout.'
"$here/sxml" compile "$here/examples/checked/calibration" --target all --out "$work/out"
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '[{"raw":16777216,"offset":-1,"scale":0.5},{"raw":1.5,"offset":-3.5,"scale":0.1}]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '[8388608,0.5]' ]]
cat > "$work/input/app.xml" <<'XML'
<application><interface entry="run"><function name="run" params="f64" result="array:bool"/></interface><query source="main.xq"/></application>
XML
cat > "$work/input/main.xq" <<'XQ'
declare variable $x as xs:double external;
[1e0 div $x eq xs:double("-INF"), $x div $x ne $x div $x, xs:double(xs:float($x)) eq $x]
XQ
"$here/sxml" compile "$work/input" --target all --out "$work/out"
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '[-0,0,1.5,16777217,5e-324]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '[[true,true,true],[false,true,true],[false,false,true],[false,false,false],[false,false,false]]' ]]
echo 'Mixed precision, signed zero, NaN, subnormal input and binary32 rounding passed on all three targets.'
cat > "$work/input/app.xml" <<'XML'
<application><interface entry="run"><resource uri="urn:sxml:test:library" source="support module.xqm"/>
  <function name="run" params="u32" result="seq:string"/></interface>
  <query source="main.xq" argument="Q{urn:example}number"/></application>
XML
cat > "$work/input/support module.xqm" <<'XQ'
module namespace support="urn:sxml:test:lib";
declare function support:words($n as xs:integer) as xs:string* {('value', string($n))};
XQ
cat > "$work/input/main.xq" <<'XQ'
import module namespace s="urn:sxml:test:lib" at "urn:sxml:test:library";
declare variable $Q{urn:example}number as xs:integer external;
s:words($Q{urn:example}number)
XQ
"$here/sxml" compile "$work/input" --target all --out "$work/out"
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '[0,4294967295]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '[["value","0"],["value","4294967295"]]' ]]
echo 'A manifest-supplied module and namespaced external input passed on all targets.'
cat > "$work/input/app.xml" <<'XML'
<application><interface entry="run"><record name="Bindings">
  <field name="label" type="string"/><field name="values" type="seq:u32"/></record>
  <function name="run" params="Bindings" result="seq:string"/></interface><query source="main.xq"/></application>
XML
cat > "$work/input/main.xq" <<'XQ'
declare variable $Q{urn:stats}values as xs:integer* external;
declare variable $label as xs:string external;
($label, $Q{urn:stats}values ! concat($label,.))
XQ
"$here/sxml" compile "$work/input" --target all --out "$work/out"
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '[{"label":"V","values":[]},{"label":"π","values":[2,8]}]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '[["V"],["π","π2","π8"]]' ]]
echo 'Multiple external values bound by field name in a different declaration order on all three targets.'
"$here/sxml" compile "$here/examples/checked/modes" --target all --out "$work/out"
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '[[],[{"uri":"","name":"article","parent":0,"last":2,"attrs":[]},{"uri":"","name":"cite","parent":1,"last":2,"attrs":[{"uri":"","name":"ref","value":"  a   b "}]}]]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '[[],["a b"]]' ]]
echo 'Native XSLT rule selection and recursive mode dispatch compiled with Python absent from PATH.'
cat > "$work/input/app.xml" <<'XML'
<application><interface entry="run"><function name="run" params="string" result="string"/></interface>
  <stylesheet source="params.xsl" initial-template="start"><static-param name="enabled" as="xs:boolean" value="true"/></stylesheet>
</application>
XML
cat > "$work/input/params.xsl" <<'XML'
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:param name="enabled" static="yes" required="yes"/><xsl:param name="value" required="yes"/>
  <xsl:template name="start" use-when="$enabled"><xsl:sequence select="$value || '!'"/></xsl:template>
  <xsl:template name="start" use-when="not($enabled)"><xsl:sequence select="'disabled'"/></xsl:template>
</xsl:stylesheet>
XML
"$here/sxml" compile "$work/input" --target all --out "$work/out"
"$CC" -I "$work/out" "$here/portable/tests/native.c" "$work/out/libapp.a" -o "$work/out/native"
result=$(echo '["π","ready"]' | node "$here/portable/tests/targets.mjs" "$work/out")
[[ $result = '["π!","ready!"]' ]]
echo 'Typed static configuration and a runtime parameter passed on all three targets with Python absent from PATH.'

"$here/sxml" compile "$here/../codemode" --target all --out "$work/codemode"
node "$here/../codemode/tests/compiled.mjs" "$work/codemode"
echo 'Code Mode built from its package root and ran with Python absent from PATH.'
