(: Compile fixed-width big-endian records to bounds-checked JS or freestanding C readers. :)
declare variable $target external;
declare variable $c := $target eq "c";
declare variable $lf := codepoints-to-string(10);

declare function local:field($field) {
  string-join(
    for $v in $field/load
    let $i := $v/@byte
    let $raw := if ($c) then concat("(uint32_t)b[", $i, "]") else concat("b[o + ", $i, "]")
    let $shift := if (xs:integer($v/@shift) eq 0) then $raw else concat("(", $raw, " >> ", $v/@shift, ")")
    let $part := if (xs:integer($v/@mask) eq 255) then $shift else concat("(", $shift, " &amp; ", $v/@mask, ")")
    return if (xs:integer($v/@factor) eq 1) then $part else concat($part, " * ", $v/@factor), " + ")
};

declare function local:reader($r) {
  let $name := string($r/@name)
  let $size := xs:integer($r/@bytes)
  return if ($c) then string-join((
      concat("struct h2_", $name, " {"),
      for $f in $r/field return concat("  uint32_t ", $f/@name, ";"),
      "};",
      concat("static inline int h2_read_", $name, "(const uint8_t *b, size_t n, struct h2_", $name, " *out) {"),
      concat("  if (n < ", $size, ") return 0;"),
      for $f in $r/field return concat("  out->", $f/@name, " = ", local:field($f), ";"),
      "  return 1;", "}"
    ), $lf)
    else string-join((
      concat("export function read_", $name, "(b, o = 0) {"),
      concat("  if (!Number.isSafeInteger(o) || o < 0 || o > b.length - ", $size, ") throw new RangeError('short wire record');"),
      "  return {",
      for $f in $r/field return concat("    ", $f/@name, ": ", local:field($f), ","),
      "  };", "}"
    ), $lf)
};

declare function local:guards($w) {
  let $frag := $w/fragments
  return string-join((
    if ($c) then "static inline int h2_guard(uint32_t length, uint32_t type, uint32_t flags, uint32_t stream, uint32_t max, int first, uint32_t pending) {"
            else "export function h2_guard(length, type, flags, stream, max, first, pending) {",
    concat("  if (first &amp;&amp; (type != ", xs:integer($w/opening/@type), " || (flags &amp; ", xs:integer($w/opening/@reject-flag), "))) return 1;"),
    "  if (length > max) return 6;",
    concat("  if (pending ? (type != ", xs:integer($frag/@next), " || stream != pending) : (type == ", xs:integer($frag/@next), ")) return 1;"),
    "  switch (type) {",
    for $f in $w/frames/frame return (
      concat("    case ", xs:integer($f/@type), ":"),
      if ($f/@stream = "zero") then "      if (stream) return 1;" else
      if ($f/@stream = "nonzero") then "      if (!stream) return 1;" else (),
      if ($f/@size) then concat("      if (length != ", xs:integer($f/@size), ") return ", if ($f/@size-error = "stream") then 262 else 6, ";") else (),
      if ($f/@min) then concat("      if (length < ", xs:integer($f/@min), ") return 6;") else (),
      if ($f/@multiple) then concat("      if (length % ", xs:integer($f/@multiple), ") return 6;") else (),
      if ($f/@empty-flag) then concat("      if ((flags &amp; ", xs:integer($f/@empty-flag), ") &amp;&amp; length) return 6;") else (),
      "      break;"
    ), "  }", "  return 0;", "}",
    if ($c) then "static inline uint32_t h2_pending(uint32_t type, uint32_t flags, uint32_t stream) {"
            else "export function h2_pending(type, flags, stream) {",
    concat("  return (", string-join(for $t in (tokenize($frag/@begin, " "), $frag/@next)
           return concat("type == ", xs:integer($t)), " || "), ") &amp;&amp; !(flags &amp; ",
           xs:integer($frag/@end-flag), ") ? stream : 0;"), "}"
  ), $lf)
};

let $w := /plan
return if (not($target = ("js","c")) or empty($w)) then error((), "Unsupported target or byte order")
else string-join((
  if ($c) then ("#ifndef H2_WIRE_H", "#define H2_WIRE_H", "#include <stdint.h>", "#include <stddef.h>") else (),
  for $r in $w/record return local:reader($r),
  local:guards($w),
  if ($c) then "#endif" else concat("export const frameRules = ", serialize(map:merge(
    for $f in $w/frames/frame return map:entry(string($f/@type), map:merge((
      map:entry("name",string($f/@name)), map:entry("stream",string($f/@stream)),
      for $a in $f/(@size|@min|@multiple) return map:entry(local-name($a),xs:integer($a))
    )))
  ), map {"method":"json"}), ";")
), concat($lf,$lf))
