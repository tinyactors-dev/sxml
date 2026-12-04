module namespace con="urn:sxml:compiler:construct";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";

import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";

declare function con:mixed-content($n,$source,$interface) {
 let $previous:=ir:local($n,'previousAtomic'),$empty:=<string value=""/>,
     $items:=s:iterate(document{<content/>}/*,'map',$source,function($one,$pos,$size){
       v:dispatch(ir:local($n,'contentNode'),$one,'#node',function($branch){
         if ($branch?type='#node') then ir:val('#node',<set name="{$previous}">{ir:lit(0)}</set>,$branch?value)
         else let $text:=s:string(document{<text/>}/*,$branch),$name:=ir:local($n,'contentText'),
             $spaced:=ir:val('string',($text?steps,<let name="{$name}">{$text?value}</let>,
               <if>{ir:reg($previous)}<set name="{$name}">{ir:call('concat',(<string value=" "/>,ir:reg($name)))}</set></if>,
               <set name="{$previous}">{ir:lit(1)}</set>),ir:reg($name))
           return con:leaf(document{<leaf/>}/*,3,$empty,$empty,$empty,$spaced)
       })
     },$interface)
 return map:put($items,'steps',(<let name="{$previous}">{ir:lit(0)}</let>,$items?steps))
};

declare function con:leaf($n,$kind,$name,$uri,$prefix,$value) {
 ir:bind($n,'#node',$value?steps,ir:call('node_leaf',(ir:lit($kind),$name,$uri,$value?value,$prefix)))
};

declare function con:build($n,$value,$interface) {
 let $kind:=string($n/@kind),$empty:=<string value=""/>,$q:=$n/expanded_qname,
     $name:=if ($q) then <string value="{$q/@name}"/> else $empty,
     $prefix:=if ($q) then <string value="{$q/@prefix}"/> else $empty,
     $uri:=if ($q) then <string value="{$q/@uri}"/> else $empty,
     $sep:=ir:val('string',(),<string value=" "/>),
     $word:=s:item($value?type),$source:=ir:use($value),$xslt:=xs:integer($n/@flags) idiv 8 mod 2
 return if ($kind=('attribute','element') and (empty($q) or $q/@name='xmlns' or
       $q/@uri='http://www.w3.org/2000/xmlns/' or (($q/@prefix='xml') ne ($q/@uri='http://www.w3.org/XML/1998/namespace'))))
   then error((),'Node construction requires a valid statically known expanded name')
 else if ($kind=('text','attribute')) then
   let $str:=s:join($source,$sep,$interface),
       $text:=if ($kind='attribute' and $q/@name='id' and $q/@uri='http://www.w3.org/XML/1998/namespace')
              then ir:val('string',$str?steps,ir:call('normalize_space',$str?value)) else $str,
       $leaf:=con:leaf($n,if ($kind='text') then 3 else 2,$name,$uri,$prefix,$text)
   return if ($kind='attribute' or not(starts-with($value?type,'seq:'))) then map:put($leaf,'steps',($value?steps,$leaf?steps))
          else if ($value?type='seq:#empty') then $value
          else let $one:=s:as($n,$leaf,'seq:#node'),$out:=ir:local($n,'optionalText')
               return ir:val('seq:#node',($value?steps,<let name="{$out}">{$empty}</let>,
                   <if>{s:size($value),$one?steps}<set name="{$out}">{$one?value}</set></if>),ir:reg($out))
 else if ($kind=('element','document')) then
   let $items:=if (v:is($word) and v:members($word)='#node') then con:mixed-content($n,$source,$interface)
        else if ($word=('#node','#document','#empty')) then
        (if (starts-with($value?type,'seq:')) then $source else s:as($n,$source,'seq:'||$word))
        else let $str:=s:join($source,$sep,$interface),
                 $leaf:=con:leaf(document{<leaf/>}/*,3,$empty,$empty,$empty,$str)
             return s:as($n,$leaf,'seq:#node'),
       $doc:=$kind='document'
   return ir:bind($n,if ($doc) then '#document' else '#node',($value?steps,$items?steps),
       ir:call('node_container',(ir:lit(xs:integer(not($doc))),$name,$uri,$items?value,ir:lit($xslt),$empty,$prefix)))
 else error((),'Unsupported node constructor '||$kind)
};
