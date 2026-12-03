string-join((
  '#include "values.h"', '#include "guards.h"',
  for $r in /plan/record
  let $name := string($r/@name)
  return (concat("enum { h2_size_", $name, " = ", $r/@bytes, " };"), concat("struct h2_", $name, " {"),
    for $f in $r/field return concat("  uint32_t ", $f/@name, ";"),
    "};",
    concat("static inline int h2_read_", $name, "(const uint8_t *p, size_t n, struct h2_", $name, " *out) {"),
    concat("  if (n < ", $r/@bytes, ") return 0;"),
    "  bc_span b = {p,n};",
    for $f in $r/field return concat("  out->",$f/@name, " = value_", $name, "_",$f/@name,"(b);"),
    "  return 1;", "}")
), codepoints-to-string(10))
