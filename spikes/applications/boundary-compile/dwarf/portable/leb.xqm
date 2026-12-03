module namespace leb="urn:portable:dwarf:leb";
(: A DWARF LEB operand uses at most ten octets. Two unsigned halves preserve
   all signed and unsigned 64-bit bit patterns on every target. :)
declare function leb:read($in as map(*)) as map(*) { leb:scan($in,$in?offset) };
declare function leb:scan($in as map(*),$p as xs:integer) as map(*) {
  if ($p ge array:size($in?bytes)) then map{"status":"truncated","next":$p,"lo":0,"hi":0}
  else let $b:=$in?bytes($p+1), $d:=$b mod 128
  return if ($p - $in?offset eq 9 and ($b ge 128 or
         (if ($in?signed) then ($d ne 0 and $d ne 127) else $d gt 1)))
     then map{"status":"overflow","next":$in?offset,"lo":0,"hi":0}
     else if ($b ge 128) then leb:scan($in,$p+1)
     else let $fill:=if ($in?signed and $d ge 64) then 4294967295 else 0
          return leb:fold($in,$p+1,$p+1,$fill,$fill)
};
declare function leb:fold($in as map(*),$p as xs:integer,$end as xs:integer,$lo as xs:integer,$hi as xs:integer) as map(*) {
  if ($p eq $in?offset) then map{"status":"ok","next":$end,"lo":$lo,"hi":$hi}
  else leb:fold($in,$p - 1,$end,($lo mod 33554432)*128+($in?bytes($p) mod 128),
               ($hi mod 33554432)*128+($lo idiv 33554432))
};
