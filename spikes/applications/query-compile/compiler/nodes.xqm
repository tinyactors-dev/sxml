module namespace nodeir="urn:sxml:compiler:nodes";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
declare variable $nodeir:kinds:=map{'document':0,'element':1,'attribute':2,'text':3,'comment':4,'processing_instruction':5,'namespace':6};
declare function nodeir:layout($layout,$interface) {
 let $fields:=$interface/record[@name=ir:member($layout)]/field,$attrs:=string($fields[5]/@type),
     $af:=$interface/record[@name=ir:member($attrs)]/field
 return if (not(starts-with($layout,'array:'))) then ''
   else if (deep-equal(subsequence($fields,1,6)/@name/string(),('kind','parent','last','name','uri','value')) and
            deep-equal(subsequence($fields,1,6)/@type/string(),('u32','u32','u32','string','string','string')) and
            deep-equal(subsequence($fields,7)/@name/string(),for $k in ('prefix','baseUri','idFlags') where $fields/@name=$k return $k) and
            (every $extra in subsequence($fields,7) satisfies $extra/@type=(if ($extra/@name='idFlags') then 'u32' else 'string'))) then 'nodes'
   else if (deep-equal($fields/@name/string(),('parent','last','uri','name','attrs')) and
            deep-equal(subsequence($fields/@type/string(),1,4),('u32','u32','string','string')) and starts-with($attrs,'array:') and
            deep-equal($af/@name/string(),('uri','name','value')) and deep-equal($af/@type/string(),('string','string','string'))) then 'elements'
   else ''
};
declare function nodeir:tape($layout,$interface) { nodeir:layout($layout,$interface) ne '' };
declare function nodeir:document($n,$v,$interface) {
 let $shape:=nodeir:layout($v?type,$interface),
     $fields:=$interface/record[@name=ir:member($v?type)]/field,
     $flags:=index-of($fields/@name/string(),'idFlags')
 return if ($shape='nodes') then ir:bind($n,'#document',$v?steps,ir:call('node_document',($v?value,ir:lit(if ($flags) then $flags - 1 else 0),ir:lit(xs:integer(exists($fields[@name='prefix']))),<string value=""/>)))
 else if ($shape='elements') then ir:bind($n,'#document',$v?steps,ir:call('element_document',($v?value,<string value=""/>)))
 else error((),'Unrecognized document boundary layout')
};
declare function nodeir:root($node) {
 <sub>{$node}<mul><sub>{ir:read($node,1),ir:lit(1)}</sub>{ir:lit(2)}</mul></sub>
};
declare function nodeir:at($root,$i) {
 <add>{$root}<mul><sub>{$i,ir:lit(1)}</sub>{ir:lit(2)}</mul></add>
};
declare function nodeir:step($n,$source) {
 let $axis:=string($n/@axis),$type:=string($n/@type),$source-ref:=$source?value,
     $pos:=ir:read($source-ref,1),$source-row:=ir:read($source-ref,0),$last:=ir:read($source-row,2),
     $ancestor:=$axis=('ancestor','ancestor_or_self'),$reverse:=$ancestor or $axis=('preceding','preceding_sibling'),
     $root-name:=ir:local($n,'root'),$root:=ir:reg($root-name),$i-name:=ir:local($n,'i'),$i:=ir:reg($i-name),
     $ref:=nodeir:at($root,$i),$row-name:=ir:local($n,'row'),$row:=ir:reg($row-name),$kind:=ir:read($row,0),
     $ordinary:=<and><ne>{$kind,ir:lit(2)}</ne><ne>{$kind,ir:lit(6)}</ne></and>,
     $initial:=if ($axis=('parent','ancestor')) then ir:read($source-row,1)
        else if ($axis=('self','descendant_or_self','ancestor_or_self')) then $pos
        else if ($reverse) then <sub>{$pos,ir:lit(1)}</sub> else if ($axis='following') then <add>{$last,ir:lit(1)}</add>
        else <add>{$pos,ir:lit(1)}</add>,
     $end:=if ($axis=('self','parent')) then $initial else if ($axis=('following','following_sibling')) then ir:read(ir:read($root,0),2) else $last,
     $accept:=switch($axis)
       case 'self' case 'parent' case 'ancestor' case 'ancestor_or_self' return ()
       case 'attribute' return (<eq>{$kind,ir:lit(2)}</eq>,<eq>{ir:read($row,1),$pos}</eq>)
       case 'child' return ($ordinary,<eq>{ir:read($row,1),$pos}</eq>)
       case 'descendant_or_self' return <not><and><ne>{$i,$pos}</ne><not>{$ordinary}</not></and></not>
       case 'descendant' case 'following' return $ordinary
       case 'preceding' return ($ordinary,<lt>{ir:read($row,2),$pos}</lt>)
       case 'preceding_sibling' case 'following_sibling' return ($ordinary,<eq>{ir:read($row,1),ir:read($source-row,1)}</eq>,
         <and><ne>{ir:read($source-row,0),ir:lit(2)}</ne><ne>{ir:read($source-row,0),ir:lit(6)}</ne></and>)
       default return error((),'Unsupported axis '||$axis),
     $tests:=($accept,if ($type=('any','node')) then () else if ($type='jnode') then ir:lit(0)
        else if (map:contains($nodeir:kinds,$type)) then <eq>{$kind,ir:lit($nodeir:kinds($type))}</eq>
        else error((),'Unsupported node kind on '||$axis||' axis: '||$type),
        for $name at $j in ('name','uri') let $a:=$n/@*[name()=$name] where exists($a)
        return ir:eq('string',ir:read($row,$j+2),<string value="{string($a)}"/>)),
     $match:=fold-left($tests,ir:lit(1),function($p,$t){<and>{$p,$t}</and>}),
     $b:=ir:record($n,'builder',for $j in 1 to 3 return ir:val('u32',(),ir:lit(0)),false())
 return if (not($source?type=('#document','#node'))) then error((),'Step requires a supported document node')
 else ir:bind($n,'seq:#node',($source?steps,$b?steps,<let name="{$root-name}">{nodeir:root($source-ref)}</let>,
   <let name="{$i-name}">{$initial}</let>,<while>{if ($reverse) then $i else <and>{$i}<le>{$i,$end}</le></and>}
     <let name="{$row-name}">{ir:read($ref,0)}</let>
     <if>{$match}<let name="{ir:local($n,'push')}">{ir:call('push',($b?value,$ref))}</let></if>
     <set name="{$i-name}">{if ($ancestor) then ir:read($row,1) else if ($reverse) then <sub>{$i,ir:lit(1)}</sub> else <add>{$i,ir:lit(1)}</add>}</set>
   </while>),ir:call('finish',$b?value))
};

declare function nodeir:name($n,$source,$op) {
 let $many:=starts-with($source?type,'seq:'),$p:=$source?value,
     $node:=if ($many) then <index>{$p,ir:lit(1)}</index> else $p,$row:=ir:read($node,0),
     $t:=if ($op='namespace-uri') then '#uri' else 'string',$empty:=<string value=""/>,
     $local:=ir:read($row,3),$prefix:=ir:read($row,6),$out:=ir:local($n,'name'),
     $assign:=if ($op='name') then (<set name="{$out}">{$local}</set>,
       <if>{ir:read($prefix,0)}<set name="{$out}">{ir:call('concat',($prefix,ir:call('concat',(<string value=":"/>,$local))))}</set></if>)
        else <set name="{$out}">{if ($op='local-name') then $local else ir:read($row,4)}</set>
 return ir:val($t,($source?steps,<let name="{$out}">{$empty}</let>,
   if ($source?type='seq:#empty') then () else if ($many) then <if>{ir:read($p,0)}
      <if><eq>{ir:read($p,0),ir:lit(1)}</eq>{$assign}<else><set name="{$out}"><fail>{ir:lit(100)}</fail></set></else></if></if>
   else $assign),ir:reg($out))
};

declare function nodeir:node-name($n,$source) {
 let $empty:=<string value=""/>,$out:=ir:local($n,'qnameResult'),
     $many:=starts-with($source?type,'seq:'),$v:=$source?value,$node:=if ($many) then <index>{$v,ir:lit(1)}</index> else $v,
     $row:=ir:read($node,0),$local:=ir:read($row,3),
     $q:=ir:record($n,'#qname',for $i in (4,3,6) return ir:val('string',(),ir:read($row,$i)),false()),
     $one:=ir:local($n,'named'),$save:=<if>{ir:read($local,0),$q?steps}
       <let name="{$one}"><alloc>{ir:lit(2)}</alloc></let><write>{ir:reg($one),ir:lit(1)}</write>
       <write><add>{ir:reg($one),ir:lit(1)}</add>{$q?value}</write><set name="{$out}">{ir:reg($one)}</set></if>
 return ir:val('seq:#qname',($source?steps,<let name="{$out}">{$empty}</let>,
   if ($source?type='seq:#empty') then () else if ($many) then <if>{ir:read($v,0)}
       <if><eq>{ir:read($v,0),ir:lit(1)}</eq>{$save}<else><set name="{$out}"><fail>{ir:lit(100)}</fail></set></else></if></if>
   else $save),ir:reg($out))
};

(: Attributes and namespaces precede the children in the document-order tape.
 : If the last descendant is an attribute of a deeper element, that element
 : itself proves that this node has children. :)
declare function nodeir:has-children($n,$node) {
 let $ref:=$node?value,$position:=ir:read($ref,1),$last:=ir:read(ir:read($ref,0),2),
     $name:=ir:local($n,'children'),$result:=ir:reg($name),
     $row-name:=ir:local($n,'lastRow'),$row:=ir:reg($row-name),$kind:=ir:read($row,0)
 return ir:val('bool',(<let name="{$name}"><gt>{$last,$position}</gt></let>,<if>{$result}
   <let name="{$row-name}">{ir:read(nodeir:at(nodeir:root($ref),$last),0)}</let>
   <if><eq>{ir:read($row,1),$position}</eq>
     <set name="{$name}"><and><ne>{$kind,ir:lit(2)}</ne><ne>{$kind,ir:lit(6)}</ne></and></set></if></if>),$result)
};
declare function nodeir:nilled($n,$node) {
 let $name:=ir:local($n,'nilled'),$out:=ir:reg($name)
 return ir:val('seq:bool',(<let name="{$name}"><alloc>{ir:lit(2)}</alloc></let>,
    <write>{$out}<eq>{ir:read(ir:read($node?value,0),0),ir:lit(1)}</eq></write>,
    <write><add>{$out,ir:lit(1)}</add>{ir:lit(0)}</write>),$out)
};
