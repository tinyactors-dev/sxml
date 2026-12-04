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
declare function con:misc($n,$target,$atoms,$interface) {
 let $pi:=$n/@kind='pi',$empty:=<string value=""/>,
     $name:=if ($pi and $target?type!='#error') then
        ir:bind(document{<piName/>}/*,'string',$target?steps,ir:call('pi_name',($target?value,$empty,<string value="xml"/>)))
        else $target,
     $text:=if ($atoms?type='#error') then $atoms else s:join($atoms,ir:val('string',(),<string value=" "/>),$interface)
 return if (($name?type,$text?type)='#error') then ir:val('#error',($name?steps,$text?steps),ir:lit(0))
 else let $value:=ir:val('string',($name?steps,$text?steps),ir:call('misc_node_text',($text?value,ir:lit(xs:integer($pi)))) )
      return con:leaf($n,if ($pi) then 5 else 4,($name?value,$empty)[1],$empty,$empty,$value)
};

declare variable $con:xml := 'http://www.w3.org/XML/1998/namespace';
declare variable $con:xmlns := 'http://www.w3.org/2000/xmlns/';
declare function con:name($n,$kind,$given) {
 let $q:=($n/expanded_qname,$given?qname)[1],$empty:=<string value=""/>,
     $attribute:=$kind='attribute',$code:=if ($attribute) then 172 else 173
 return if (not($kind=('element','attribute'))) then map{'name':$empty,'uri':$empty,'prefix':$empty,'id':ir:lit(0)}
 else if ($q) then
    let $uri:=string($q/@uri),$local:=string($q/@name),$p:=string($q/@prefix),
        $prefix:=if ($attribute and $p='' and $uri!='') then (if ($uri=$con:xml) then 'xml' else 'ns0') else $p,
        $invalid:=$prefix='xmlns' or $uri=$con:xmlns or (($prefix='xml') ne ($uri=$con:xml)) or
                  ($attribute and $local='xmlns' and $prefix='')
    return map{'name':<string value="{$local}"/>,'uri':<string value="{$uri}"/>,'prefix':<string value="{$prefix}"/>,
               'id':ir:lit(xs:integer($local='id' and $uri=$con:xml)),
               'steps':($given?steps,if ($invalid) then <let name="{ir:local($n,'invalidName')}"><fail>{ir:lit($code)}</fail></let> else ())}
 else if ($given?type='#qname') then
    let $uri:=ir:read($given?value,0),$local:=ir:read($given?value,1),$p:=ir:read($given?value,2),
        $prefix:=ir:local($n,'prefix'),$out:=ir:reg($prefix),
        $matches:=function($word,$text){ir:call('string_eq',($word,<string value="{$text}"/>))},
        $xml:=$matches($uri,$con:xml),$bad:=<let name="{ir:local($n,'reserved')}"><fail>{ir:lit($code)}</fail></let>
    return map{'name':$local,'uri':$uri,'prefix':$out,'id':<and>{$xml,$matches($local,'id')}</and>,
        'steps':($given?steps,<let name="{$prefix}">{$p}</let>,
          if ($attribute) then <if><and><not>{ir:read($out,0)}</not>{ir:read($uri,0)}</and>
            <set name="{$prefix}"><string value="ns0"/></set><if>{$xml}<set name="{$prefix}"><string value="xml"/></set></if></if> else (),
          <if>{$matches($out,'xmlns'),$bad}</if>,<if>{$matches($uri,$con:xmlns),$bad}</if>,
          <if><ne>{$matches($out,'xml'),$xml}</ne>{$bad}</if>,
          if ($attribute) then <if><and><not>{ir:read($out,0)}</not>{$matches($local,'xmlns')}</and>{$bad}</if>
          else <if><not>{ir:read($uri,0)}</not><set name="{$prefix}">{$empty}</set></if>)}
 else error((),'Computed node name requires a QName, got '||$given?type)
};
declare function con:content($n,$value,$interface) {
 if ($value?type='#error') then $value else
 let $source:=ir:use($value),$word:=s:item($value?type),$empty:=<string value=""/>,
     $sep:=ir:val('string',(),<string value=" "/>),
     $items:=if (v:is($word) and v:members($word)='#node') then con:mixed-content($n,$source,$interface)
        else if ($word=('#node','#document','#empty')) then
        (if (starts-with($value?type,'seq:')) then $source else s:as($n,$source,'seq:'||$word))
        else let $str:=s:join($source,$sep,$interface),
                 $leaf:=con:leaf(document{<leaf/>}/*,3,$empty,$empty,$empty,$str)
             return s:as($n,$leaf,'seq:#node')
 return map:put($items,'steps',($value?steps,$items?steps))
};
declare function con:build($n,$value,$interface,$given) {
 if ($value?type='#error') then ir:val('#error',($given?steps,$value?steps),$value?value) else
 let $kind:=string($n/@kind),$empty:=<string value=""/>,
     $parts:=con:name($n,$kind,$given),$name:=$parts?name,$uri:=$parts?uri,$prefix:=$parts?prefix,
     $sep:=ir:val('string',(),<string value=" "/>),
     $source:=ir:use($value),$xslt:=xs:integer($n/@flags) idiv 8 mod 2
 return if ($kind=('text','attribute')) then
   let $str:=s:join($source,$sep,$interface),$id:=$parts?id,$r:=ir:local($n,'attributeValue'),
       $text:=if ($kind='text' or $id/self::literal[@value='0']) then $str
              else if ($id/self::literal) then ir:val('string',$str?steps,ir:call('normalize_space',$str?value))
              else ir:val('string',($str?steps,<let name="{$r}">{$str?value}</let>,
                   <if>{$id}<set name="{$r}">{ir:call('normalize_space',ir:reg($r))}</set></if>),ir:reg($r)),
       $leaf:=con:leaf($n,if ($kind='text') then 3 else 2,$name,$uri,$prefix,$text)
   return if ($kind='attribute' or not(starts-with($value?type,'seq:'))) then map:put($leaf,'steps',($parts?steps,$value?steps,$leaf?steps))
          else if ($value?type='seq:#empty') then $value
          else let $one:=s:as($n,$leaf,'seq:#node'),$out:=ir:local($n,'optionalText')
               return ir:val('seq:#node',($value?steps,<let name="{$out}">{$empty}</let>,
                   <if>{s:size($value),$one?steps}<set name="{$out}">{$one?value}</set></if>),ir:reg($out))
 else if ($kind=('element','document')) then
   let $items:=con:content($n,$value,$interface),$doc:=$kind='document'
   return ir:bind($n,if ($doc) then '#document' else '#node',($parts?steps,$items?steps),
       ir:call('node_container',(ir:lit(xs:integer(not($doc))),$name,$uri,$items?value,ir:lit($xslt),$empty,$prefix)))
 else error((),'Unsupported node constructor '||$kind)
};
