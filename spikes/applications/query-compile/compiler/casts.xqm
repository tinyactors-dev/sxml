module namespace cast="urn:sxml:compiler:casts";
import module namespace xb="urn:sxml:compiler:binary" at "binary.xqm";
import module namespace qn="urn:sxml:compiler:qnames" at "qnames.xqm";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";
import module namespace dec="urn:sxml:compiler:decimal" at "decimal.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

declare function cast:boolean-item($n,$item,$interface) {
 let $t:=$item?type
 return if (v:is($t)) then v:dispatch(ir:local($n,'convertedUnion'),$item,'bool',function($a){cast:boolean-item($n,$a,$interface)})
 else if ($t=('bool','u32','#integer','#decimal','f32','f64')) then s:test($n,$item,(),$interface)
 else if ($t=('string','#ncname','#atomized-node','#untyped')) then
    let $str:=s:string($n,$item),$text:=ir:local($n,'lexical'),$out:=ir:local($n,'bool'),
        $matches:=function($a,$b){<not><and>{for $v in ($a,$b) return
            <not>{ir:call('string_eq',(ir:reg($text),<string value="{$v}"/>))}</not>}</and></not>}
    return ir:val('bool',($str?steps,<let name="{$text}">{ir:call('normalize_space',$str?value)}</let>,
       <let name="{$out}">{$matches('true','1')}</let>,
       <if><not>{ir:reg($out)}</not><if><not>{$matches('false','0')}</not>
         <set name="{$out}"><fail>{ir:lit(112)}</fail></set></if></if>),ir:reg($out))
 else ir:bind($n,'#error',$item?steps,<fail>{ir:lit(100)}</fail>)
};

declare function cast:qname($n,$item,$namespaces,$mode) {
 let $t:=$item?type
 return if (v:is($t)) then v:dispatch(ir:local($n,'qnameUnion'),$item,'#qname',function($a){cast:qname($n,$a,$namespaces,$mode)})
 else if ($t='#qname') then $item
 else if ($t=('string','#ncname','#untyped','#atomized-node')) then qn:lexical($n,s:string($n,$item),$namespaces,$mode)
 else ir:bind($n,'#error',$item?steps,<fail>{ir:lit(100)}</fail>)
};
declare function cast:binary($n,$item,$type) {
 let $t:=$item?type
 return if (v:is($t)) then v:dispatch(ir:local($n,'binaryUnion'),$item,$type,function($one){
   cast:binary(document{<binary/>}/*,$one,$type)})
 else if ($t=$v:binary) then map:put($item,'type',$type)
 else if ($t=('string','#ncname','#untyped','#atomized-node')) then
   let $text:=s:string($n,$item)
   return if ($text?value/self::string) then try {
     let $lex:=string($text?value/@value),$bytes:=if ($type='#hexBinary') then xs:hexBinary($lex) else xs:hexBinary(xs:base64Binary($lex))
     return xb:literal($type,string($bytes),$text?steps)
   } catch err:FORG0001 {ir:bind($n,'#error',$text?steps,<fail>{ir:lit(112)}</fail>)}
   else ir:bind(document{<decoded/>}/*,$type,$text?steps,ir:call(if ($type='#hexBinary') then 'decode_hex' else 'decode_base64',$text?value))
 else ir:bind($n,'#error',$item?steps,<fail>{ir:lit(100)}</fail>)
};
declare function cast:decimal($n,$item) {
 let $t:=$item?type
 return if (v:is($t)) then v:dispatch(ir:local($n,'decimalUnion'),$item,'#decimal',function($a){cast:decimal($n,$a)})
 else if ($t=('#decimal','#integer')) then map:put($item,'type','#decimal')
 else if ($t=('u32','bool')) then ir:bind($n,'#decimal',$item?steps,ir:call('word_decimal',$item?value))
 else if ($t=('string','#ncname','#untyped','#atomized-node')) then
    let $text:=s:string($n,$item) return ir:bind($n,'#decimal',$text?steps,ir:call('decimal_parse',$text?value))
 else if ($t=('f32','f64')) then ir:bind($n,'#decimal',$item?steps,ir:call('format_'||$t,($item?value,ir:lit(1))))
 else ir:bind($n,'#error',$item?steps,<fail>{ir:lit(100)}</fail>)
};
declare function cast:integer($n,$item) {
 let $t:=$item?type,$text:=$item?value
 return if ($t=('u32','#integer')) then $item
 else if ($t='bool') then map:put($item,'type','u32')
 else if (v:is($t)) then v:dispatch(ir:local($n,'integerUnion'),$item,'#integer',function($a){
   let $v:=cast:integer(document{<cast/>}/*,$a)
   return if ($v?type='#error') then $v else s:as(document{<integer/>}/*,$v,'#integer')})
 else if ($t='#decimal') then ir:bind($n,'#integer',$item?steps,ir:call('decimal_integral',($text,
   <eq><index>{$text,ir:lit(1)}</index>{ir:lit(45)}</eq>)))
 else if ($t=('string','#ncname','#untyped','#atomized-node')) then
   let $str:=s:string($n,$item)
   return if ($str?value/self::string) then try {dec:integer-literal(xs:integer($str?value/@value),$str?steps)}
          catch err:FORG0001 {ir:bind($n,'#error',$str?steps,<fail>{ir:lit(112)}</fail>)}
          else ir:bind($n,'#integer',$str?steps,ir:call('integer_parse',$str?value))
 else if ($t=('f32','f64')) then
   let $wide:=fp:convert($item,'f64') return ir:bind($n,'#integer',$wide?steps,ir:call('binary_integer',$wide?value))
 else ir:bind($n,'#error',$item?steps,<fail>{ir:lit(100)}</fail>)
};

(: Function conversion accepts an integral decimal, and parses untyped atomic
 : values as integers. Comment and PI typed values are strings. :)
declare function cast:integer-argument($n,$item) {
 let $t:=$item?type,$value:=$item?value
 return if (v:is($t)) then v:dispatch(ir:local($n,'integerArgument'),$item,'#integer',function($part){
   let $one:=cast:integer-argument(document{<part/>}/*,$part)
   return if ($one?type='u32') then s:as(document{<wide/>}/*,$one,'#integer') else $one})
 else if ($t=('u32','#integer')) then $item
 else if ($t='#decimal') then ir:val('#integer',($item?steps,
      <if><ne>{ir:read($value,0),ir:call('decimal_whole_length',$value)}</ne>
         <let name="{ir:local($n,'fraction')}"><fail>{ir:lit(100)}</fail></let></if>),$value)
 else if ($t=('#untyped','#atomized-node')) then
    let $cast:=cast:integer($n,ir:use($item))
    return map:put($cast,'steps',($item?steps,if ($t='#atomized-node') then
      <if><ge>{ir:read(ir:read($value,0),0),ir:lit(4)}</ge><let name="{ir:local($n,'typedString')}"><fail>{ir:lit(100)}</fail></let></if>
      else (),$cast?steps))
 else ir:bind($n,'#error',$item?steps,<fail>{ir:lit(100)}</fail>)
};

declare function cast:uri($n,$item) {
 let $t:=$item?type
 return if (v:is($t)) then v:dispatch(ir:local($n,'uriUnion'),$item,'#uri',function($part){cast:uri($n,$part)})
 else if ($t='#uri') then $item
 else if ($t=('string','#ncname','#untyped','#atomized-node')) then
    let $text:=s:string($n,$item),$lex:=$text?value
    return if ($lex/self::string) then ir:val('#uri',$text?steps,<string value="{normalize-space(string($lex/@value))}"/>)
           else ir:bind(document{<normalizedUri/>}/*,'#uri',$text?steps,ir:call('normalize_space',$lex))
 else ir:bind($n,'#error',$item?steps,<fail>{ir:lit(100)}</fail>)
};
declare function cast:float($n,$item,$format) {
 let $t:=$item?type
 return if (v:is($t)) then v:dispatch(ir:local($n,'floatUnion'),$item,$format,function($part){cast:float($n,$part,$format)})
 else if ($t=$fp:numbers or $t='bool') then fp:convert(if ($t='bool') then map:put($item,'type','u32') else $item,$format)
 else if ($t=('string','#ncname','#untyped','#atomized-node','#decimal','#integer')) then
   let $str:=s:string($n,$item),$text:=$str?value
   return if ($text/self::string) then try {
     let $v:=fp:literal($n,$format,fp:words($format,string($text/@value)))
     return map:put($v,'steps',($str?steps,$v?steps))
   } catch err:FORG0001 {ir:bind($n,'#error',$str?steps,<fail>{ir:lit(112)}</fail>)}
   else let $parsed:=ir:call('lex_'||$format,$text)
        return ir:bind($n,$format,$str?steps,if ($format='f32') then ir:read($parsed,0) else $parsed)
 else ir:bind($n,'#error',$item?steps,<fail>{ir:lit(100)}</fail>)
};
declare function cast:number($n,$arg) {
 let $nan:=fp:literal(document{<nan/>}/*,'f64',(0,2146959360)),$t:=$arg?type
 return if ($t='#error') then $arg
 else if ($t='seq:#empty') then map:put($nan,'steps',($arg?steps,$nan?steps))
 else if ($t=($fp:numbers,'bool')) then cast:float($n,$arg,'f64')
 else let $value:=ir:bind(document{<numberInput/>}/*,$t,$arg?steps,$arg?value),
          $cast:=cast:float(document{<numberCast/>}/*,s:at($value,ir:lit(1)),'f64'),
          $out:=ir:local($n,'numberResult'),$err:=ir:local($n,'numberError'),
          $fallback:=($nan?steps,<set name="{$out}">{$nan?value}</set>),
          $convert:=<protect error="{$err}">{$cast?steps}<set name="{$out}">{$cast?value}</set><handler>{$fallback}</handler></protect>
      return ir:val('f64',($value?steps,<let name="{$out}">{ir:lit(0)}</let>,<let name="{$err}">{ir:lit(0)}</let>,
        if (starts-with($t,'seq:')) then <if>{s:size($value),$convert}<else>{$fallback}</else></if> else $convert),ir:reg($out))
};
declare function cast:real-argument($n,$v,$format) {
 let $t:=$v?type
 return if (v:is($t)) then v:dispatch(ir:local($n,'realArgument'),$v,$format,function($one){cast:real-argument($n,$one,$format)})
 else if ($t='#atomized-node') then
   let $converted:=cast:float($n,ir:use($v),$format)
   return map:put($converted,'steps',($v?steps,<if><ge>{ir:read(ir:read($v?value,0),0),ir:lit(4)}</ge>
     <let name="{ir:local($n,'stringType')}"><fail>{ir:lit(100)}</fail></let></if>,$converted?steps))
 else if ($t=($format,'u32','#integer','#decimal','#untyped') or ($t='f32' and $format='f64')) then cast:float($n,$v,$format)
 else ir:bind($n,'#error',$v?steps,<fail>{ir:lit(100)}</fail>)
};
declare function cast:is-nan($n,$arg) {
 let $t:=$arg?type
 return if ($t='#error') then $arg
 else if (v:is($t)) then v:dispatch(ir:local($n,'nanTag'),$arg,'bool',function($one){cast:is-nan($n,$one)})
 else if ($t=('f32','f64')) then
   let $bound:=ir:bind(document{<nanInput/>}/*,$t,$arg?steps,$arg?value)
   return ir:val('bool',$bound?steps,fp:binary('value_not_equal',ir:use($bound),ir:use($bound))?value)
 else ir:val('bool',$arg?steps,ir:lit(0))
};

declare function cast:singleton($n,$atom,$optional,$convert,$interface) {
 let $t:=$atom?type
 return if ($t='#error') then $atom
 else if ($t='seq:#empty') then
     (if ($optional) then $atom else ir:bind($n,'#error',$atom?steps,<fail>{ir:lit(100)}</fail>))
 else if (not(starts-with($t,'seq:'))) then $convert($atom)
 else if (not($optional)) then $convert(s:as($n,$atom,s:item($t)))
 else let $checked:=map:put($atom,'steps',($atom?steps,<if><gt>{s:size($atom),ir:lit(1)}</gt>
           <let name="{ir:local($n,'invalid')}"><fail>{ir:lit(100)}</fail></let></if>))
      return s:iterate($n,'map',$checked,function($item,$p,$size) {$convert($item)},$interface)
};

(: Evaluate the operand before this region. Only conversion failures turn a
 : castability test false. Allocation failures retain their normal behavior. :)
declare function cast:probe($n,$value) {
 let $out:=ir:local($n,'castable'),$err:=ir:local($n,'castError')
 return ir:val('bool',(<let name="{$out}">{ir:lit(1)}</let>,<let name="{$err}">{ir:lit(0)}</let>,
    <protect error="{$err}">{$value?steps}<let name="{ir:local($n,'converted')}">{$value?value}</let>
      <handler><set name="{$out}">{ir:lit(0)}</set></handler></protect>),ir:reg($out))
};
