module namespace bd="urn:sxml:compiler:binary-division";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

declare function bd:real($name) {ir:val('f64',(),ir:reg($name))};
declare function bd:copy($dest,$src) {
 (<write>{$dest,ir:read($src,0)}</write>,<write><add>{$dest,ir:lit(1)}</add>{ir:read($src,1)}</write>)
};
declare function bd:field($bits) {<mod><div>{ir:read($bits,1),ir:lit(1048576)}</div>{ir:lit(2048)}</mod>};
declare function bd:negative($bits) {<div>{ir:read($bits,1),ir:lit(2147483648)}</div>};
declare function bd:store($operation) {
 let $a:=bd:real('a'),$b:=if ($operation='minus') then bd:real('b') else ir:val('u32',(),ir:lit(2))
 return <function name="binary_{$operation}_into" params="{if ($operation='minus') then 'out a b' else 'out a'}" scratch="local">
   <let name="bits">{fp:binary($operation,$a,$b)?value}</let>{bd:copy(ir:reg('out'),ir:reg('bits'))}
   <return>{ir:reg('out')}</return></function>
};
declare function bd:render() {
 let $q:=ir:reg('q'),$i:=ir:reg('i'),$out:=ir:reg('out'),$p:=ir:reg('pos'),
     $j:=ir:reg('j'),$v:=ir:reg('v'),$one:=ir:lit(1)
 return <function name="binary_quotient_text" params="out q negative" scratch="local">
   <let name="i">{ir:read($q,0)}</let><let name="pos">{ir:reg('negative')}</let>
   <if>{$p}<write><add>{$out,$p}</add>{ir:lit(45)}</write></if>
   <let name="top">{ir:call('word_decimal',<index>{$q,$i}</index>)}</let>
   <copy-words><add>{$out,$p}</add>{ir:reg('top'),ir:read(ir:reg('top'),0)}</copy-words>
   <set name="pos"><add>{$p,ir:read(ir:reg('top'),0)}</add></set>
   <while><gt>{$i,$one}</gt><set name="i"><sub>{$i,$one}</sub></set>
     <let name="v"><index>{$q,$i}</index></let><set name="pos"><add>{$p,ir:lit(7)}</add></set><let name="j">{ir:lit(0)}</let>
     <while><lt>{$j,ir:lit(7)}</lt><write><add>{$out}<sub>{$p,$j}</sub></add><add>{ir:lit(48)}<mod>{$v,ir:lit(10)}</mod></add></write>
       <set name="v"><div>{$v,ir:lit(10)}</div></set><set name="j"><add>{$j,$one}</add></set></while>
   </while><write>{$out,$p}</write><return>{$out}</return></function>
};
(: Scaling by powers of two preserves every bit of the divisor. At each
 : subtraction the two magnitudes differ by less than a factor of two, so
 : their IEEE difference is exact, including for subnormal operands. :)
declare function bd:core($quotient) {
 let $name:=if ($quotient) then 'binary_idiv' else 'binary_mod',
     $a:=bd:real('a'),$b:=bd:real('b'),$rem:=bd:real('rem'),$scale:=bd:real('scale'),$next:=bd:real('next'),
     $out:=ir:reg('out'),$q:=ir:reg('q'),$distance:=ir:reg('distance'),$bit:=ir:reg('bit'),
     $zero:=ir:lit(0),$one:=ir:lit(1),$two:=ir:lit(2),$fpzero:=ir:val('u32',(),$zero),
     $nan:=fp:binary('value_not_equal',$b,$b)?value,
     $bad:=if ($quotient) then <return><fail>{ir:lit(123)}</fail></return>
           else (<write>{$out,$zero}</write>,<write><add>{$out,$one}</add>{ir:lit(2146959360)}</write>,<return>{$out}</return>),
     $done:=<return>{if ($quotient) then <string value="0"/> else $a?value}</return>,
     $main:=(<let name="size">{$two}</let>,if ($quotient) then
       <if><ge>{bd:field($a?value),bd:field($b?value)}</ge>
         <set name="size"><add><div><add><sub>{bd:field($a?value),bd:field($b?value)}</sub>{ir:lit(54)}</add>{ir:lit(3)}</div>{ir:lit(4)}</add></set></if> else (),
       <let name="out"><alloc>{ir:reg('size')}</alloc></let>,<return>{ir:call($name||'_into',($out,$a?value,$b?value))}</return>)
 return (
 <function name="{$name}" params="a b">{
   if ($quotient) then $main else
     (<implementation target="js"><return><fp-kernel format="f64"><fp-native-remainder format="f64">{
       fp:operand($a,'f64'),fp:operand($b,'f64')}</fp-native-remainder></fp-kernel></return></implementation>,
      <implementation target="c">{$main}</implementation>)}</function>,
 <function name="{$name}_into" params="out a b" scratch="local">
   <if>{fp:binary('value_equal',$b,$fpzero)?value,
       if ($quotient) then <return><fail>{ir:lit(105)}</fail></return> else $bad}</if>
   <if><or><eq>{bd:field($a?value),ir:lit(2047)}</eq>{$nan}</or>{$bad}</if>
   <if><eq>{bd:field($b?value),ir:lit(2047)}</eq>{$done}</if>
   <let name="rem">{fp:unary('abs',$a)?value}</let><let name="scale">{fp:unary('abs',$b)?value}</let>
   <if>{fp:binary('value_less',$rem,$scale)?value,$done}</if>
   <let name="next"><alloc>{$two}</alloc></let><let name="distance">{$zero}</let>
   <while>{$one}<set name="next">{ir:call('binary_multiply_into',($next?value,$scale?value))}</set>
     <if>{fp:binary('value_greater',$next,$rem)?value}<break/></if>
     {bd:copy($scale?value,$next?value)}<set name="distance"><add>{$distance,$one}</add></set></while>
   {if ($quotient) then <let name="q">{ir:call('limb_new',($zero,<add><div>{$distance,ir:lit(21)}</div>{ir:lit(4)}</add>))}</let> else ()}
   <while>{$one}<let name="bit">{fp:binary('value_greater_or_equal',$rem,$scale)?value}</let>
     <if>{$bit}<set name="rem">{ir:call('binary_minus_into',($rem?value,$rem?value,$scale?value))}</set></if>
     {if ($quotient) then <set name="q">{ir:call('limb_scale',($q,$two,$bit))}</set> else ()}
     <if><not>{$distance}</not><break/></if><set name="distance"><sub>{$distance,$one}</sub></set>
     <set name="scale">{ir:call('binary_divide_into',($scale?value,$scale?value))}</set></while>
   {if ($quotient) then <return>{ir:call('binary_quotient_text',($out,$q,<ne>{bd:negative($a?value),bd:negative($b?value)}</ne>))}</return>
    else (<write>{$out,ir:read($rem?value,0)}</write>,
          <write><add>{$out,$one}</add><add>{ir:read($rem?value,1)}<mul>{bd:negative($a?value),ir:lit(2147483648)}</mul></add></write>,
          <return>{$out}</return>)}
 </function>)
};
