module namespace fp="urn:sxml:compiler:float";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
declare namespace bin="http://expath.org/ns/binary";

declare variable $fp:ops := map {
 'plus':'+','minus':'-','multiply':'*','divide':'/',
 'value_equal':'==','value_not_equal':'!=','value_less':'&lt;','value_greater':'>',
 'value_less_or_equal':'&lt;=','value_greater_or_equal':'>=',
 'general_equal':'==','general_not_equal':'!=','general_less':'&lt;','general_greater':'>',
 'general_less_or_equal':'&lt;=','general_greater_or_equal':'>='
};
declare function fp:operand($v,$format) {
 if ($v?value/self::fp-kernel) then $v?value/*
 else <fp-input type="{$v?type}" format="{$format}">{$v?value}</fp-input>
};
declare function fp:binary($op,$l,$r) {
 let $t:=($l?type,$r?type),$bool:=starts-with($op,'value_') or starts-with($op,'general_'),
     $format:=if ($t='f64' or ($bool and $t='u32')) then 'f64' else 'f32'
 return if ($op=('modulo','integer_divide','idiv')) then
   let $operands:=for $value in ($l,$r) return fp:convert(fp:convert($value,$format),'f64')?value,
       $rem:=$op='modulo',
       $result:=ir:val(if ($rem) then 'f64' else '#integer',($l?steps,$r?steps),
                       ir:call(if ($rem) then 'binary_mod' else 'binary_idiv',$operands))
   return if ($rem) then fp:convert($result,$format) else $result
 else if (not(map:contains($fp:ops,$op)) or (some $i in $t satisfies not($i=('f32','f64','u32'))))
        then error((),'Unsupported floating operation '||$op||' for '||string-join($t,', '))
 else ir:val(if ($bool) then 'bool' else $format,($l?steps,$r?steps),
   <fp-kernel format="{if ($bool) then 'bool' else $format}"><fp-op op="{$op}" format="{$format}">{
     fp:operand($l,$format),fp:operand($r,$format)}</fp-op></fp-kernel>)
};
declare variable $fp:numbers:=('u32','f32','f64');

(: Every binary32 value and every unsigned boundary word is exactly representable
 : in binary64. XPath same-key equality also equates all NaNs and both zeros. :)
declare function fp:same-key($a,$b) {
 let $eq:=<fp-kernel format="bool"><fp-op op="value_equal" format="f64">{
      for $v in ($a,$b) return <fp-cast format="f64">{fp:operand($v,'f64')}</fp-cast>
     }</fp-op></fp-kernel>,$nan:=function($v){
       if ($v?type='u32') then ir:lit(0) else fp:binary('value_not_equal',$v,$v)?value}
 return <not><and><not>{$eq}</not><not><and>{$nan($a),$nan($b)}</and></not></and></not>
};

declare function fp:convert($v,$type) {
 if ($v?type=$type) then $v else ir:val($type,$v?steps,
    <fp-kernel format="{$type}"><fp-cast format="{$type}">{fp:operand($v,$type)}</fp-cast></fp-kernel>)
};
declare function fp:unary($op,$v) {
 ir:val($v?type,$v?steps,<fp-kernel format="{$v?type}"><fp-unary op="{$op}" format="{$v?type}">{
     fp:operand($v,$v?type)}</fp-unary></fp-kernel>)
};
declare function fp:key-library() {
 <function name="same_key_f64" params="a b"><return>{
    fp:same-key(ir:val('f64',(),ir:reg('a')),ir:val('f64',(),ir:reg('b')))}</return></function>
};
declare function fp:words($type,$value) {
 let $bytes:=if ($type='f32') then bin:pack-float(xs:float($value),'little-endian')
             else bin:pack-double(xs:double($value),'little-endian')
 return (bin:unpack-unsigned-integer($bytes,0,4,'little-endian'),
         if ($type='f64') then bin:unpack-unsigned-integer($bytes,4,4,'little-endian') else ())
};
declare function fp:literal($n,$type,$words) {
 if ($type='f32') then ir:val('f32',(),ir:lit(exactly-one($words)))
 else ir:record($n,'f64',$words ! ir:val('u32',(),ir:lit(.)),false())
};
declare function fp:real($n,$js,$word) as xs:string {
 let $format:=string($n/@format)
 return if (not($format=('f32','f64'))) then error((),'Invalid floating-point format') else
 if ($n/self::fp-input) then
   let $v:=$word(exactly-one($n/*))
   return switch(string($n/@type))
    case 'f32' return 'fp_unpack32('||$v||')'
    case 'f64' return 'fp_unpack64(c,'||$v||')'
    case 'u32' return if ($js) then (if ($format='f32') then 'Math.fround('||$v||')' else $v)
                     else '('||(if ($format='f32') then 'float' else 'double')||')('||$v||')'
    default return error((),'Invalid floating operand')
 else if ($n/self::fp-negate or $n/self::fp-cast) then
   let $v:=fp:real(exactly-one($n/*),$js,$word)
   return if ($n/self::fp-negate) then '(-'||$v||')' else if ($format='f32') then
     (if ($js) then 'Math.fround(' else '(float)(')||$v||')'
     else (if ($js) then '(' else '(double)(')||$v||')'
 else if ($n/self::fp-unary and $n/@op=('abs','floor','ceiling')) then
   let $op:=if ($n/@op='ceiling') then 'ceil' else string($n/@op),
       $v:=fp:real(exactly-one($n/*),$js,$word)
   return (if ($js) then 'Math.'||$op||'('||$v||')'
           else if ($op='abs') then 'fp_abs('||$v||')'
           else 'fp_integral('||$v||','||xs:integer($op='ceil')||')')
 else if ($n/self::fp-native-remainder and $js) then
   '('||string-join($n/* ! fp:real(.,$js,$word),' % ')||')'
 else if ($n/self::fp-op and count($n/*)=2 and map:contains($fp:ops,string($n/@op))) then
   let $value:='('||fp:real($n/*[1],$js,$word)||' '||$fp:ops(string($n/@op))||' '||fp:real($n/*[2],$js,$word)||')'
   return if ($format='f32' and not(matches($n/@op,'^(value|general)_'))) then
       (if ($js) then 'Math.fround' else '(float)')||$value else $value
 else error((),'Invalid floating expression '||name($n))
};
