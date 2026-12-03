(: Pure XQuery evaluator for the selected DWARF profile. The JSON fixture
   provides byte arrays for the four host sections. All positions are zero-based. :)
declare variable $case external;
declare variable $db := json-doc($case);
declare variable $parts := ("info","abbrev","strings","line_strings");
declare variable $kinds := ("unsigned","signed","address","unit-ref","section-offset","flag","text","block");
declare function local:line($words) { string-join($words ! string(.), " ") };
declare function local:bad($part,$at,$why) {
  error(xs:QName("local:invalid"),local:line(("error",index-of($parts,$part) - 1,$at,$why)))
};
declare function local:size($part) { array:size($db?sections($part)) };
declare function local:uint($part,$p,$n,$end) {
  if ($p + $n gt $end) then local:bad($part,$end,"truncated")
  else let $bytes := for $i in 1 to $n return xs:integer($db?sections($part)($p+$i))
       return fold-left(if ($db?order = "big") then $bytes else reverse($bytes), 0,
                        function($v,$b){$v * 256 + $b})
};
declare function local:leb($part,$start,$p,$end,$signed,$factor,$acc) {
  let $b := local:uint($part,$p,1,$end)
  let $lo := $b mod 128
  let $v := $acc + $lo * $factor
  return if ($p - $start = 9 and ($b ge 128 or
      (if ($signed) then not($lo = (0,127)) else $lo gt 1)))
    then local:bad($part,$start,"overflow")
    else if ($b lt 128) then map{"n":$p+1,"v":if ($signed and $lo ge 64) then $v - 128*$factor else $v}
    else local:leb($part,$start,$p+1,$end,$signed,$factor*128,$v)
};
declare function local:number($part,$p,$end,$op,$aw,$ow) {
  if ($op = ("uleb","sleb")) then local:leb($part,$p,$p,$end,$op = "sleb",1,0)
  else let $width := if ($op = "address-width") then $aw else if ($op = "offset-width") then $ow else xs:integer($op)
       return map{"v":local:uint($part,$p,$width,$end),"n":$p+$width}
};
declare function local:specs($p,$specs) {
  let $end := local:size("abbrev")
  let $a := local:number("abbrev",$p,$end,"uleb",0,0)
  let $f := local:number("abbrev",$a?n,$end,"uleb",0,0)
  return if ($a?v = 0 and $f?v = 0) then map{"specs":$specs,"n":$f?n}
    else if ($a?v = 0 or $f?v = 0) then local:bad("abbrev",$p,"bad_abbrev")
    else let $c := if ($f?v = 33) then local:number("abbrev",$f?n,$end,"sleb",0,0)
                   else map{"v":0,"n":$f?n}
         return local:specs($c?n,array:append($specs,map{"name":$a?v,"form":$f?v,"imm":$c?v}))
};
declare function local:table($p,$table) {
  let $end := local:size("abbrev")
  return if ($p gt $end) then local:bad("abbrev",$p,"truncated")
  else let $c := local:number("abbrev",$p,$end,"uleb",0,0)
       return if ($c?v = 0) then $table
       else if (map:contains($table,$c?v)) then local:bad("abbrev",$p,"bad_abbrev")
       else let $t := local:number("abbrev",$c?n,$end,"uleb",0,0)
            let $k := local:uint("abbrev",$t?n,1,$end)
            return if ($t?v = 0 or $k gt 1) then local:bad("abbrev",$p,"bad_abbrev")
            else let $s := local:specs($t?n+1,[])
                 return local:table($s?n,map:put($table,$c?v,map{"tag":$t?v,"kids":$k,"specs":$s?specs}))
};
declare function local:hex($s) {
  fold-left(string-to-codepoints(substring($s,3)),0,function($v,$c){$v*16+(if ($c ge 97) then $c - 87 else $c - 48)})
};
declare variable $forms := map:merge(for $f in doc("tables/forms.xml")/forms/form return map:entry(local:hex($f/@code),$f));
declare function local:cstring($part,$start,$end) {
  if ($start gt $end) then local:bad($part,$start,"truncated")
  else let $null := (for $i in ($start+1) to $end where $db?sections($part)($i) = 0 return $i)[1]
       return if (empty($null)) then local:bad($part,$start,"unterminated") else $null - $start - 1
};
declare function local:attribute($p,$spec,$u) {
  let $f := $forms($spec?form)
  let $op := string($f/@read)
  let $type := string($f/@value)
  let $value := if (empty($f)) then local:bad("info",$p,"unsupported_form")
    else if ($op = ("one","declaration")) then map{"n":$p,"v":if ($op = "one") then 1 else $spec?imm}
    else if ($op = ("cstring","string-ref")) then
      let $ref := if ($op = "cstring") then map{"v":$p,"n":$p}
                  else local:number("info",$p,$u?end,"offset-width",0,$u?ow)
      let $part := if ($op = "cstring") then "info" else string($f/@section)
      let $len := local:cstring($part,$ref?v,if ($part = "info") then $u?end else local:size($part))
      return map{"n":if ($part = "info") then $p+$len+1 else $ref?n,"v":(index-of($parts,$part)-1,$ref?v,$len)}
    else if ($op = "block") then
      let $len := local:number("info",$p,$u?end,string($f/@length),0,0)
      return if ($len?n+$len?v gt $u?end) then local:bad("info",$len?n,"truncated")
             else map{"n":$len?n+$len?v,"v":(0,$len?n,$len?v)}
    else local:number("info",$p,$u?end,$op,$u?aw,$u?ow)
  return map{"n":$value?n,"line":local:line(("attr",$spec?name,$spec?form,index-of($kinds,$type)-1,
    if ($type = "flag") then xs:integer($value?v ne 0) else $value?v))}
};
declare function local:entries($p,$u,$table,$depth,$root) {
  if ($p = $u?end) then (if ($root and $depth = 0) then "end_unit" else local:bad("info",$p,"bad_tree"))
  else let $c := local:number("info",$p,$u?end,"uleb",0,0)
       return if ($c?v = 0) then (if ($depth = 0) then local:bad("info",$p,"bad_tree")
         else ("end_children",local:entries($c?n,$u,$table,$depth - 1,$root)))
       else if ($root and $depth = 0) then local:bad("info",$p,"bad_tree")
       else let $d := $table($c?v)
            return if (empty($d)) then local:bad("info",$p,"unknown_code")
            else let $attrs := fold-left($d?specs?*,map{"n":$c?n,"lines":()},function($acc,$s){
              let $v := local:attribute($acc?n,$s,$u)
              return map{"n":$v?n,"lines":($acc?lines,$v?line)}
            })
            return (local:line(("entry",$p,$c?v,$d?tag,$d?kids)), $attrs?lines,
                    local:entries($attrs?n,$u,$table,$depth+$d?kids,true()))
};
declare function local:units($p) {
  let $size := local:size("info")
  return if ($p = $size) then "done"
  else let $initial := local:uint("info",$p,4,$size)
       let $wide := $initial = 4294967295
       let $ow := if ($wide) then 8 else 4
       let $head := $p + (if ($wide) then 12 else 4)
       let $end := $head + (if ($wide) then local:uint("info",$p+4,8,$size) else $initial)
       return if (($initial ge 4294967280 and not($wide)) or $end gt $size) then local:bad("info",$p,"bad_length")
       else let $v := local:uint("info",$head,2,$end)
            let $t := local:uint("info",$head+2,1,$end)
            return if ($v ne 5 or $t ne 1) then local:bad("info",$p,"unsupported_unit")
            else let $aw := local:uint("info",$head+3,1,$end)
                 return if (not($aw = (1,2,4,8))) then local:bad("info",$p,"unsupported_unit")
                 else let $ab := local:uint("info",$head+4,$ow,$end)
                      let $u := map{"aw":$aw,"ow":$ow,"end":$end}
                      return (local:line(("unit",$p,$end,$ab,$ow,$aw)),
                       local:entries($head+4+$ow,$u,local:table($ab,map{}),0,false()),local:units($end))
};
try { string-join(local:units(0),codepoints-to-string(10)) } catch local:invalid { $err:description }
