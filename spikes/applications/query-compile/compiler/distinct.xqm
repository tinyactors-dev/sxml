module namespace dist="urn:sxml:compiler:distinct";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";
import module namespace d="urn:sxml:compiler:deep-equal" at "deep-equal.xqm";

declare function dist:text($word,$type) {
 if ($type='#atomized-node') then ir:read(ir:read($word,0),5) else $word
};
declare function dist:equal($a,$b,$t,$ascii) {
 if (v:is($t)) then ir:call('tag_equal',($a,$b,ir:lit(xs:integer($ascii))))
 else if ($t=('string','#ncname','#uri','#atomized-node')) then
   ir:call(if ($ascii) then 'ascii_equal' else 'string_eq',(dist:text($a,$t),dist:text($b,$t)))
 else d:equal(ir:val($t,(),$a),ir:val($t,(),$b),'distinct',(),())?value
};
declare function dist:hash($word,$t,$ascii) {
 if (v:is($t)) then ir:call('tag_hash',($word,ir:lit(xs:integer($ascii))))
 else if ($t=('bool','u32')) then $word
 else if ($t='f32') then ir:call('float_hash',($word,ir:lit(0),ir:lit(2139095040)))
 else if ($t='f64') then ir:call('float_hash',(ir:read($word,1),ir:read($word,0),ir:lit(2146435072)))
 else if ($t='#qname') then <wrap-add>{for $i in (0,1) return ir:call('text_hash',(ir:read($word,$i),ir:lit(0)))}</wrap-add>
 else ir:call('text_hash',(dist:text($word,$t),ir:lit(xs:integer($ascii))))
};

declare function dist:run($n,$fn,$v,$collation) {
 let $ascii-uri:='http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive',
     $uri:=if (empty($collation) or $collation?type='seq:#empty') then 'http://www.w3.org/2005/xpath-functions/collation/codepoint'
           else string($collation?value/self::string/@value),
     $ascii:=$uri=$ascii-uri,$type:=s:item($v?type),$bool:=$fn=('all-equal','all-different'),
     $steps:=($v?steps,$collation?steps),$size:=s:size($v),
     $prefix:=ir:local($n,'distinct'),$reg:=function($name){ir:reg($prefix||$name)},
     $i:=$reg('i'),$item:=$reg('item'),$out:=$reg('out'),$table:=$reg('table'),
     $capacity:=$reg('capacity'),$slot:=$reg('slot'),$at:=<add>{$table,$slot}</add>,
     $prev:=$reg('prev'),$used:=$reg('used'),$one:=ir:lit(1),$zero:=ir:lit(0),
     $append:=(<set name="{$used/@name}"><add>{$used,$one}</add></set>,<write><add>{$out,$used}</add>{$item}</write>)
 return if (not($ascii or $uri='http://www.w3.org/2005/xpath-functions/collation/codepoint')) then
   error((),'A supported statically known collation is required for '||$fn)
 else if ($v?type='#error') then $v
 else if ($type='#empty' or not(starts-with($v?type,'seq:'))) then
   if ($bool) then ir:val('bool',$steps,$one)
   else if ($fn='duplicate-values' or $type='#empty') then ir:val('seq:#empty',$steps,<string value=""/>)
   else map:put($v,'steps',$steps)
 else if (not(v:is($type)) and not($type=('bool','u32','f32','f64','string','#ncname','#uri','#atomized-node','#qname'))) then
   error((),'Unsupported distinctness comparison for '||$type)
 else if ($fn='all-equal') then ir:val('bool',($steps,<let name="{$out/@name}">{$one}</let>,
   <let name="{$i/@name}">{$one}</let>,<while><lt>{$i,$size}</lt>
     <set name="{$i/@name}"><add>{$i,$one}</add></set>
     <if><not>{dist:equal(s:at($v,$one)?value,s:at($v,$i)?value,$type,$ascii)}</not>
       <set name="{$out/@name}">{$zero}</set><break/></if></while>),$out)
 else ir:val(if ($bool) then 'bool' else $v?type,($steps,
   <let name="{$capacity/@name}"><add><mul>{$size,ir:lit(2)}</mul>{$one}</add></let>,
   <let name="{$table/@name}"><alloc>{$capacity}</alloc></let>,<let name="{$i/@name}">{$zero}</let>,
   <while><lt>{$i,$capacity}</lt><write><add>{$table,$i}</add>{$zero}</write>
     <set name="{$i/@name}"><add>{$i,$one}</add></set></while>,
   <let name="{$out/@name}">{if ($bool) then $one else <alloc><add>{$size,$one}</add></alloc>}</let>,
   if ($bool) then () else <let name="{$used/@name}">{$zero}</let>,
   <set name="{$i/@name}">{$zero}</set>,
   <while><lt>{$i,$size}</lt><set name="{$i/@name}"><add>{$i,$one}</add></set>
     <let name="{$item/@name}">{s:at($v,$i)?value}</let>
     <let name="{$slot/@name}"><mod>{dist:hash($item,$type,$ascii),$capacity}</mod></let>
     <let name="{$prev/@name}"><read>{$at}</read></let>
     <while>{$prev}
       <let name="{$prefix}index">{$prev}</let>{
         if ($fn='duplicate-values') then <if><gt>{$prev,$size}</gt>
           <set name="{$prefix}index"><sub>{$prev,$size}</sub></set></if> else ()}
       <if>{dist:equal(s:at($v,$reg('index'))?value,$item,$type,$ascii)}<break/></if>
       <set name="{$slot/@name}"><mod><add>{$slot,$one}</add>{$capacity}</mod></set>
       <set name="{$prev/@name}"><read>{$at}</read></set>
     </while>
     <if><not>{$prev}</not><write>{$at,$i}</write>{
       if ($fn='distinct-values') then $append
       else if ($bool) then <else><set name="{$out/@name}">{$zero}</set><break/></else>
       else <else><if><le>{$prev,$size}</le><write>{$at,<add>{$prev,$size}</add>}</write>{$append}</if></else>
     }</if>
   </while>,if ($bool) then () else <write>{$out,$used}</write>),$out)
};
