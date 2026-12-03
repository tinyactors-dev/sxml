declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare variable $manifest := doc("../../app.xml")/machine-application;
declare variable $grammar := invisible-xml()(unparsed-text(resolve-uri($manifest/@grammar,base-uri($manifest))))/ixml;
declare variable $nodes := $grammar//*[not(self::member)];
declare variable $sheet := doc(resolve-uri($manifest/@stylesheet,base-uri($manifest)))/xsl:stylesheet;
declare function local:id($n){if (count($n) ne 1) then error((),"unresolved grammar node") else count($nodes[. << $n])+1};
declare function local:point($s){
  if (starts-with($s,"#")) then fold-left(string-to-codepoints(upper-case(substring($s,2))),0,
       function($n,$c){$n*16+(if ($c ge 65) then $c - 55 else $c - 48)})
  else exactly-one(string-to-codepoints($s))
};
declare function local:production($n){
  let $tag:=local-name($n)
  return if (not($tag=("rule","alt","alts","option","repeat0","repeat1","nonterminal","literal","inclusion"))
      or $n/@mark[. ne "-"] or $n/@tmark[. ne "-"]) then error((),concat("unsupported grammar production ",$tag))
  else map{"tag":$tag,"name":string($n/@name),"visible":$tag="rule" and empty($n/@mark),
    "children":array{if ($tag="nonterminal") then local:id($grammar/rule[@name=$n/@name]) else $n/*[not(self::member)] ! local:id(.)},
    "text":array{string-to-codepoints(string($n/@string))},"ranges":array{for $m in $n/member
     let $start:=if ($m/@hex) then concat("#",$m/@hex) else string(($m/@from,$m/@string)[1])
     return map{"low":local:point($start),"high":local:point(string(($m/@to,$start)[1]))}}}
};
declare function local:q($s){concat('"',replace(string($s),'"','""'),'"')};
declare function local:kids($selector,$body){
  if ($selector="." ) then $body else
  if ($selector="*" or $selector=$grammar/rule/@name) then concat('array{for $child in $n?children?* ',
     if ($selector="*") then '' else concat('where $child?name eq ',local:q($selector)),
     ' return (let $n:=$child return (',$body,'))?*}')
  else error((),concat("unsupported child selection ",$selector))
};
declare function local:body($nodes){
  let $parts:=for $n in $nodes
    let $op:=local-name($n),$avt:=string(($n/@name,$n/@value)[1]),
        $capture:=if ($avt="") then '""' else if (matches($avt,'^\{[a-zA-Z][a-zA-Z0-9_-]*\}$'))
          then concat('vm:capture($source,$n,',local:q(substring($avt,2,string-length($avt)-2)),',1)') else error((),"unsupported capture"),
        $sel:=string(($n/@select,"*")[1])
    return if ($n/self::xsl:apply-templates) then local:kids($sel,'vm:tree($source,$n)')
      else if ($n/self::xsl:for-each) then local:kids($sel,local:body($n/*))
      else if ($op=("code","scope","repeat","when","if-null","foreach","collect","select")) then
          concat('vm:group(',local:q($op),',',$capture,',',local:body($n/*),')')
      else if ($op="int") then concat('[vm:literalInt(',$capture,',1,0)]')
      else if ($op=("str","const","bind","store","load","done","guard","not","eq","array","record","get","append","put","includes","size","unique","request"))
        then concat('[vm:instruction(',local:q($op),',',$capture,',0)]')
      else error((),concat("unsupported lowering instruction ",name($n)))
  return if (empty($parts)) then "[]" else if (count($parts)=1) then $parts
     else concat("array{(",string-join($parts ! concat("(",.,")?*"),","),")}")
};
let $tables:=serialize(array{$nodes ! local:production(.)},map{"method":"json"})
return string-join((
  replace(unparsed-text("../evaluator/evaluator.xqm"),'"../../control.xqm"',local:q(resolve-uri("../../control.xqm",static-base-uri())),'q'),
  concat("declare variable $vm:grammar := parse-json('",replace($tables,"'","''"),"');"),
  unparsed-text("parser.xqm.in"),
  'declare function vm:tree($source as xs:string,$n as map(*)) as array(*) {',
  for $t in $sheet/xsl:template
  return if ($t/@match=$grammar/rule/@name) then concat('if ($n?name eq ',local:q($t/@match),') then (',local:body($t/*),') else ')
    else error((),concat("unsupported template pattern ",$t/@match)),
  concat(local:kids("*",'vm:tree($source,$n)'),'};')
),codepoints-to-string(10))
