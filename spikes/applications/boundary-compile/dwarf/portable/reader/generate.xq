(: Compile the existing reader.xml through its own form-expansion stylesheet.
   Resolve cursor expressions using an iXML grammar; emit an ordinary module. :)
declare variable $machine := /machine;
declare variable $binding := doc("../../binding.xml")/projection;
declare variable $registers := sort(distinct-values(($machine//set/@name,$machine//read/@into)/string()));
declare variable $parts := tokenize($machine/@parts," ");
declare variable $kinds := tokenize($machine/@kinds," ");
declare variable $parse := invisible-xml(unparsed-text("expr.ixml"),map{"fail-on-error":true()});
declare variable $nl := codepoints-to-string(10);
declare function local:id($name,$items) {
  let $n:=index-of($items,string($name))
  return if (count($n) ne 1) then error((),concat("unknown reader identifier ",$name)) else $n
};
declare function local:q($s){concat('"',$s,'"')};
declare function local:call($name,$args){concat("d:",$name,"(",string-join($args,","),")")};
declare function local:register($name){concat("$s?regs(",local:id($name,$registers),")")};
declare function local:number($n) {
  if (starts-with($n,"0x")) then fold-left(string-to-codepoints(substring($n,3)),0,
    function($v,$c){$v*16+(if ($c ge 97) then $c - 87 else $c - 48)}) else xs:integer($n)
};
declare function local:word($x) {local:call("w",string($x))};
declare function local:expr($n,$bool){
  let $tag:=local-name($n),$nodes:=$n/*
  return if ($tag=("disjunction","conjunction","comparison","addition") and count($nodes)=1) then local:expr($nodes[1],$bool)
   else if ($tag=("disjunction","conjunction")) then concat("(",string-join($nodes ! local:expr(.,true()),if ($tag="disjunction") then " or " else " and "),")")
   else if ($tag="comparison") then
     let $a:=local:expr($nodes[1],false()), $op:=string($nodes[2]), $right:=$nodes[3]
     return if ($op="in") then concat("(",string-join($right//choices/number ! local:call("eq",($a,local:word(local:number(.))))," or "),")")
       else let $b:=local:expr($right,false())
            return if ($op="!=") then concat("not(",local:call("eq",($a,$b)),")")
               else if ($op="==") then local:call("eq",($a,$b))
               else if ($op=">=") then local:call("le",($b,$a)) else local:call("le",($a,$b))
   else let $v:=if ($tag="addition") then fold-left(1 to (count($nodes) idiv 2),local:expr($nodes[1],false()),
       function($a,$i){local:call(if ($nodes[2*$i]="+") then "plus" else "minus",($a,local:expr($nodes[2*$i+1],false())))})
     else if ($tag="number") then local:word(local:number($n))
     else if ($tag="name") then
       if ($n=$registers) then local:register($n)
       else if ($n=$parts) then local:word(local:id($n,$parts)-1) else local:word(local:id($n,$kinds)-1)
     else if ($tag="call") then
       let $fn:=string($n/name),$args:=$nodes[position()>1]
       return if ($fn="pos") then concat("$s?pos(",local:id(string($args[1]),$parts),")")
         else if ($fn="size") then local:call("size",("$s",string(local:id(string($args[1]),$parts))))
         else if ($fn="rows") then local:word("array:size($s?rows)")
         else if ($fn="lookup") then local:call("lookup",("$s",$args ! local:expr(.,false()),"array:size($s?table)"))
         else if ($fn="cell") then concat("$s?rows(",local:expr($args[1],false()),"?lo+1)?cells(",local:expr($args[2],false()),"?lo+1)")
         else error((),concat("unsupported cursor function ",$fn))
     else error((),concat("unsupported expression ",$tag))
   return if ($bool) then concat("not(",local:call("eq",($v,local:word(0))),")") else $v
};
declare function local:translate($text,$bool){
  let $tree:=$parse(string($text))
  return if ($tree//@Q{http://invisiblexml.org/NS}state) then error((),concat("ambiguous expression ",$text)) else local:expr($tree/*,$bool)
};
declare function local:branch($test,$a,$b){concat("if (",$test,") then (",$a,") else (",$b,")")};
declare function local:walk($s,$next){concat('d:walk(map:put(',$s,',"pc",',local:q($next),'))')};
declare function local:fields($event){
  let $fields:=$binding/event[@name=$event]/field
  return if ($event="attr") then (
     $fields/@from ! local:register(.),local:register("kind"),local:register("value"),local:register("part_id"),local:register("length"))
  else $fields/@from ! local:register(.)
};
declare function local:body($nodes){
  let $n:=$nodes[1],$rest:=subsequence($nodes,2),$op:=local-name($n),$p:=if ($n/@part) then string(local:id($n/@part,$parts)) else ""
  return if (empty($n)) then error((),"state has no transfer")
    else if ($op="done") then "$s?out"
    else if ($op="goto") then local:walk("$s",$n/@state)
    else if ($op="yield") then local:walk(local:call("emit",("$s",local:q($n/@event),concat("[",string-join(local:fields($n/@event),","),"]"))),$n/@next)
    else if ($op="if") then local:branch(local:translate($n/@test,true()),local:body(($n/*,$rest)),local:body($rest))
    else if ($op="switch") then fold-right($n/case,local:body(($n/default/*,$rest)),
      function($c,$fallback){local:branch(local:call("eq",(local:translate($n/@on,false()),local:word(local:number($c/@value)))),local:body(($c/*,$rest)),$fallback)})
    else if ($op=("require","fail")) then
      let $err:=concat(local:call("fail",("$s",$p,local:translate($n/@at,false()),local:q($n/@why))),"?out")
      return if ($op="fail") then $err else local:branch(local:translate($n/@test,true()),local:body($rest),$err)
    else let $update:=
      if ($op="set") then local:call("reg",("$s",string(local:id($n/@name,$registers)),local:translate($n/@to,false())))
      else if ($op="read") then local:call("read",("$s",$p,local:q(string($n/@kind)),if ($n/@width) then concat(local:translate($n/@width,false()),"?lo") else "0",string(local:id($n/@into,$registers))))
      else if ($op=("limit","seek","skip")) then local:call($op,("$s",$p,local:translate(($n/@to,$n/@count)[1],false())))
      else if ($op="append") then concat('map:put($s,"rows",array:append($s?rows,map{"cells":[',string-join(for $k in ("a","b","c","d") return local:translate($n/@*[name()=$k],false()),","),']}))')
      else if ($op="index") then concat('map:put($s,"table",array:append($s?table,map{',string-join(for $k in ("scope","key","value") return concat(local:q($k),":",local:translate($n/@*[name()=$k],false())),","),'}))')
      else error((),concat("unsupported cursor instruction ",$op))
      return concat("let $s := ",$update,$nl,"return ",
        if ($op=("read","limit","seek","skip")) then local:branch('$s?out?reason ne ""',"$s?out",local:body($rest)) else local:body($rest))
};
let $zeros:=concat("[",string-join($parts ! "d:w(0)",","),"]")
return string-join((
  unparsed-text("cursor.xqm.in"),
  'declare function d:run($obj as map(*)) as map(*) {',
  concat('let $s:=map{"obj":$obj,"pc":"unit","regs":[',string-join($registers ! "d:w(0)",","),'],"rows":[],"table":[],"pos":',$zeros,
    ',"limit":array{$obj?parts?* ! d:plus(.?base,d:w(array:size(.?bytes)))},"out":map{"events":[],"reason":"","part":0,"offset":d:w(0)}} return d:walk($s) };'),
  'declare function d:walk($s as map(*)) as map(*) {',
  for $state in $machine/state return concat('if ($s?pc eq ',local:q($state/@name),') then (',local:body($state/*),') else '),
  '$s?out };'),$nl)
