module namespace docs="urn:sxml:compiler:documents";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

(: Sealing a literal document freezes its XDM tree and identity at link time.
 : Keep the logical URI independent of the source path in the build manifest. :)
declare function docs:request($n,$value,$fn,$base) {
 let $available:=$fn='doc-available',$t:=$value?type
 return if ($t='seq:#empty') then
    if ($available) then ir:val('bool',$value?steps,ir:lit(0)) else $value
 else if ($t=('string','#untyped','#uri') and $value?value/self::string) then
   let $href:=string($value?value/@value),
       $scheme-error:=matches($href,'^[^/?#]*:') and not(matches($href,'^[A-Za-z][A-Za-z0-9+.\-]*:')),
       $uri:=try {string(resolve-uri($href,$base))} catch err:FORG0002 {()}
   return if ($scheme-error or empty($uri)) then ir:bind($n,if ($available) then 'bool' else '#error',$value?steps,
      if ($available) then ir:lit(0) else <fail>{ir:lit(if ($scheme-error) then 180 else 179)}</fail>)
   else ir:bind($n,if ($available) then 'bool' else '#document',$value?steps,
      <document-request uri="{$uri}" available="{$available}"/>)
 else error((),'Document lookup requires a statically resolved URI')
};
declare function docs:tree($uri,$source,$materialize) {
 let $document:=if (starts-with($source,'file:')) then try {doc($source)} catch * {()} else ()
 return <tree uri="{$uri}" available="{exists($document)}">{
   if (empty($document) or not($materialize)) then () else
   let $nodes:=($document/descendant-or-self::node() | $document//@*),
       $positions:=map:merge(for $n at $p in $nodes return map:entry(generate-id($n),$p)),
       $ends:=fold-right($nodes,{},function($n,$m){
          let $id:=generate-id($n),$end:=($m($id),$positions($id))[1],$parent:=$n/parent::node()
          return if (empty($parent) or map:contains($m,generate-id($parent))) then $m else map:put($m,generate-id($parent),$end)
       })
   for $n at $p in $nodes let $id:=generate-id($n)
   return <row kind="{typeswitch($n) case document-node() return 0 case element() return 1 case attribute() return 2
             case text() return 3 case comment() return 4 case processing-instruction() return 5 default return error()}"
      parent="{($positions(generate-id($n/parent::node())),0)[1]}" last="{($ends($id),$p)[1]}"
      name="{local-name($n)}" uri="{namespace-uri($n)}" value="{string($n)}" prefix="{prefix-from-QName(node-name($n))}"/>
 }</tree>
};
declare function docs:trees($requests,$interface) {
 for $u in distinct-values($requests/@uri) order by $u
 return docs:tree($u,string(($interface/resource[@uri=$u]/@source,$u)[1]),exists($requests[@uri=$u and @available='false']))
};
declare function docs:pack($trees,$start,$refs) {
 fold-left($trees,map{'end':$start,'docs':()},function($packed,$tree){
    let $base:=$packed?end,$count:=count($tree/row),$data:=$base+2*$count
    return map{'end':$data+7*$count,'docs':($packed?docs,<document uri="{$tree/@uri}" ref="{$base}" available="{$tree/@available}"
      words="{string-join((for $i in 1 to $count return ($data+7*($i - 1),$i),
        for $n in $tree/row return ($n/@kind,$n/@parent,$n/@last,for $s in ($n/@name,$n/@uri,$n/@value,$n/@prefix) return $refs(string($s)))),' ')}"/>)}
 })
};

(: document-uri exists on the original document. Copies have new identities. :)
declare function docs:uri-decoder($trees) {
 <function name="packaged_document_uri" params="node">{
   for $tree in $trees[row] return
     <if><eq>{ir:reg('node')}<document-request uri="{$tree/@uri}" available="false"/></eq>
       <let name="uri"><alloc>{ir:lit(2)}</alloc></let>
       <write>{ir:reg('uri'),ir:lit(1)}</write>
       <write><add>{ir:reg('uri'),ir:lit(1)}</add><string value="{$tree/@uri}"/></write>
       <return>{ir:reg('uri')}</return></if>
 }<return><string value=""/></return></function>
};
