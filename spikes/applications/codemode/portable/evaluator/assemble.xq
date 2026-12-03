(: Apply the existing grammar and source-language stylesheet before execution.
   Instruction displacements count records, independent of the target ISA. :)
declare variable $grammar external;
declare variable $sheet external;
declare variable $source external;
declare function local:i($op,$name,$amount) {
  map{"op":$op,"name":string($name),"amount":$amount}
};
declare function local:code($nodes) {
  for $n in $nodes
  let $op := local-name($n), $inner := local:code($n/*)
  return
    if ($op = "scope") then (local:i("enter","",0),$inner,local:i("exit","",0))
    else if ($op = ("collect","select","foreach")) then
      (local:i($op,$n/@name,count($inner)+1),$inner,local:i("next",$op,count($inner)+1))
    else if ($op = ("when","if-null")) then (local:i($op,"",count($inner)),$inner)
    else if ($op = "repeat") then (
      for $i at $p in $inner return if ($i?op = "guard" and $i?amount = 0)
      then local:i("when","",count($inner) - $p + 1) else $i,
      local:i("back","",count($inner)+1))
    else if ($op="int" and xs:integer($n/@value) gt 4294967295) then local:i("invalid-int",$n/@value,0)
    else local:i($op,($n/@name,$n/@value)[1],if ($op = "int") then xs:integer($n/@value) else 0)
};
let $tree := invisible-xml(unparsed-text($grammar),map{"fail-on-error":true()})(unparsed-text($source))
let $code := transform(map{"source-node":$tree,"stylesheet-node":doc($sheet),"delivery-format":"raw"})?output
return if ($tree//@Q{http://invisiblexml.org/NS}state) then error((),"ambiguous guest source")
else serialize(array{local:code(($code/self::code,$code/code)/*)},map{"method":"json"})
