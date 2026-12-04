module namespace radix="urn:sxml:compiler:radix";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";

declare function radix:finish($single,$field,$upper,$middle,$low,$negative,$order) {
 let $out:=ir:reg('out'),$sign:=<mul>{$negative,ir:lit(2147483648)}</mul>,
     $bottom:=<add><mul>{$middle,ir:lit(65536)}</mul>{$low}</add>,
     $exponent:=<mul>{$field,ir:lit(if ($single) then 8388608 else 1048576)}</mul>
 return (if ($single) then () else <if>{ir:reg('track')}<write><add>{$out,ir:lit(2)}</add>{$order}</write></if>,
         if ($single) then <write>{$out}<add>{$sign}<add>{$exponent,$bottom}</add></add></write>
         else (<write>{$out,$bottom}</write>,<write><add>{$out,ir:lit(1)}</add><add>{$sign}<add>{$exponent,$upper}</add></add></write>),
         <return>{$out}</return>)
};
declare function radix:matches-three($text,$start,$word) {
 fold-left(1 to 3,ir:lit(1),function($test,$p){
    <and>{$test}<eq><index>{$text}<add>{$start,ir:lit($p)}</add></index>{ir:lit(string-to-codepoints($word)[$p])}</eq></and>})
};
(: Both inputs are exact in the selected format. One IEEE multiply or divide
 : rounds directly to the target precision. Nine powers of ten fit in a word. :)
declare function radix:short($single) {
 let $format:=if ($single) then 'f32' else 'f64',
     $word:=fp:convert(ir:val('u32',(),ir:reg('short')),$format),
     $factor:=fp:convert(ir:val('u32',(),ir:reg('power')),$format),
     $out:=ir:reg('out'),$bits:=ir:reg('bits'),$scale:=ir:reg('scale'),
     $point:=ir:reg('point'),$saved:=ir:reg('saved'),
     $sign:=<mul>{ir:reg('negative'),ir:lit(2147483648)}</mul>
 return <if><and><not>{ir:reg('num')}</not><le>{ir:reg('short'),ir:lit(if ($single) then 16777216 else 999999999)}</le></and>
    <let name="scale">{ir:lit(0)}</let><let name="divide"><lt>{$point,$saved}</lt></let>
    <if>{ir:reg('divide')}<set name="scale"><sub>{$saved,$point}</sub></set><else><set name="scale"><sub>{$point,$saved}</sub></set></else></if>
    <if><le>{$scale,ir:lit(9)}</le><let name="power">{ir:lit(1)}</let>
      <while>{$scale}<set name="power"><mul>{ir:reg('power'),ir:lit(10)}</mul></set><set name="scale"><sub>{$scale,ir:lit(1)}</sub></set></while>
      <let name="bits">{ir:lit(0)}</let><if>{ir:reg('divide')}<set name="bits">{fp:binary('divide',$word,$factor)?value}</set>
        <else><set name="bits">{fp:binary('multiply',$word,$factor)?value}</set></else></if>
      {if ($single) then <write>{$out}<add>{$bits,$sign}</add></write>
       else (<write>{$out,ir:read($bits,0)}</write>,<write><add>{$out,ir:lit(1)}</add><add>{ir:read($bits,1),$sign}</add></write>)}
      <return>{$out}</return>
    </if></if>
};
declare function radix:parser($single) {
 let $name:=if ($single) then 'lex_f32' else 'lex_f64',
     $p:=if ($single) then 23 else 52,$bias:=if ($single) then 127 else 1023,
     $max:=ir:lit(2*$bias+1),$z:=ir:lit(0),$one:=ir:lit(1),$two:=ir:lit(2),$ten:=ir:lit(10),
     $text:=ir:reg('text'),$size:=ir:reg('size'),$i:=ir:reg('i'),$c:=ir:reg('cp'),$digit:=ir:reg('digit'),
     $negative:=ir:reg('negative'),$whole:=ir:reg('whole'),$leading:=ir:reg('leading'),$saved:=ir:reg('saved'),
     $num:=ir:reg('num'),$den:=ir:reg('den'),$exp:=ir:reg('exponent'),$limit:=ir:reg('limit'),$point:=ir:reg('point'),
     $field:=ir:reg('field'),$hi:=ir:reg('upper'),$mid:=ir:reg('middle'),$low:=ir:reg('low'),$bit:=ir:reg('bit'),
     $next:=<set name="i"><add>{$i,$one}</add></set>,
     $get:=<index>{$text,$i}</index>,
     $bad:=<return><fail>{ir:lit(112)}</fail></return>,
     $infinity:=radix:finish($single,$max,$z,$z,$z,$negative,<mul>{$negative,$two}</mul>),
     $zero:=radix:finish($single,$z,$z,$z,$z,$negative,<sub>{$two}<mul>{$negative,$two}</mul></sub>),
     $cmp:=ir:call('limb_compare',($num,$den)),
     $double-num:=<set name="num">{ir:call('limb_scale',($num,$two,$z))}</set>,
     $subtract:=<set name="num">{ir:call('limb_subtract',($num,$den))}</set>
 return (
 <function name="{$name}" params="source">
   <let name="out"><alloc>{if ($single) then $one else $two}</alloc></let>
   <return>{ir:call($name||'_into',(ir:reg('out'),ir:reg('source'),$z))}</return>
 </function>,
 <function name="{$name}_into" params="out source track" scratch="local">
   <let name="text">{ir:call('normalize_space',ir:reg('source'))}</let><let name="size">{ir:read($text,0)}</let>
   <if><not>{$size}</not>{$bad}</if>
   <let name="negative"><eq><index>{$text,$one}</index>{ir:lit(45)}</eq></let>
   <let name="i"><add>{$negative}<eq><index>{$text,$one}</index>{ir:lit(43)}</eq></add></let>
   <if><eq><sub>{$size,$i}</sub>{ir:lit(3)}</eq>
     <if>{radix:matches-three($text,$i,'INF'),radix:finish($single,$max,$z,$z,$z,$negative,$one)}</if>
     <if><and><not>{$i}</not>{radix:matches-three($text,$i,'NaN')}</and>{
       radix:finish($single,$max,if ($single) then $z else ir:lit(524288),if ($single) then ir:lit(64) else $z,$z,$z,ir:lit(3))}</if>
   </if>
   <!-- All binary64 rounding boundaries have fewer than 800 significant
        decimal digits, including the midpoint below the least subnormal.
        A discarded nonzero digit can therefore only break an exact tie. -->
   <let name="num">{$z}</let><let name="short">{$z}</let>
   <let name="saved">{$z}</let><let name="sticky">{$z}</let><let name="whole">{$z}</let>
   <let name="leading">{$z}</let><let name="dot">{$z}</let><let name="sawDigit">{$z}</let>
   <let name="expNegative">{$z}</let><let name="exponent">{$z}</let>
   <while><lt>{$i,$size}</lt>{$next}<let name="cp">{$get}</let>
     <if><eq>{$c,ir:lit(46)}</eq><if>{ir:reg('dot'),$bad}</if><set name="dot">{$one}</set><continue/></if>
     <if><and><ne>{$c,ir:lit(101)}</ne><ne>{$c,ir:lit(69)}</ne></and>
       <if><not><and><ge>{$c,ir:lit(48)}</ge><le>{$c,ir:lit(57)}</le></and></not>{$bad}</if>
       <set name="sawDigit">{$one}</set>
       <if><not>{ir:reg('dot')}</not><set name="whole"><add>{$whole,$one}</add></set></if>
       <let name="digit"><sub>{$c,ir:lit(48)}</sub></let>
       <if><and><not>{$saved}</not><not>{$digit}</not></and><set name="leading"><add>{$leading,$one}</add></set><continue/></if>
       <if><lt>{$saved,ir:lit(800)}</lt>
         <if><lt>{$saved,ir:lit(9)}</lt><set name="short"><add><mul>{ir:reg('short'),$ten}</mul>{$digit}</add></set>
           <else><if><not>{$num}</not><set name="num">{ir:call('lex_unsigned_limbs',ir:reg('short'))}</set></if>
             <set name="num">{ir:call('limb_scale',($num,$ten,$digit))}</set></else></if>
         <set name="saved"><add>{$saved,$one}</add></set>
         <else><if>{$digit}<set name="sticky">{$one}</set></if></else></if><continue/>
     </if>
     <if><eq>{$i,$size}</eq>{$bad}</if>
     <let name="sign"><index>{$text}<add>{$i,$one}</add></index></let>
     <set name="expNegative"><eq>{ir:reg('sign'),ir:lit(45)}</eq></set>
     <set name="i"><add>{$i}<add>{ir:reg('expNegative')}<eq>{ir:reg('sign'),ir:lit(43)}</eq></add></add></set>
     <if><eq>{$i,$size}</eq>{$bad}</if>
     <!-- Any larger exponent dominates even a point displaced by the whole input. -->
     <let name="limit">{ir:lit(4294967295)}</let>
     <if><lt>{$size,ir:lit(4294966271)}</lt><set name="limit"><add>{$size,ir:lit(1024)}</add></set></if>
     <while><lt>{$i,$size}</lt>{$next}<let name="cp">{$get}</let>
       <if><not><and><ge>{$c,ir:lit(48)}</ge><le>{$c,ir:lit(57)}</le></and></not>{$bad}</if>
       <let name="digit"><sub>{$c,ir:lit(48)}</sub></let>
       <if><gt>{$exp}<div><sub>{$limit,$digit}</sub>{$ten}</div></gt><set name="exponent">{$limit}</set>
         <else><set name="exponent"><add><mul>{$exp,$ten}</mul>{$digit}</add></set></else></if>
     </while>
   </while>
   <if><not>{ir:reg('sawDigit')}</not>{$bad}</if><if><not>{$saved}</not>{radix:finish($single,$z,$z,$z,$z,$negative,$one)}</if>
   <if>{ir:reg('expNegative')}
     <if><ge>{$whole,$exp}</ge><set name="whole"><sub>{$whole,$exp}</sub></set>
       <else><set name="exponent"><sub>{$exp,$whole}</sub></set>
         <if><gt>{$exp,ir:lit(324)}</gt>{$zero}</if><if><gt>{$leading,ir:lit(324)}</gt>{$zero}</if>
         <set name="leading"><add>{$leading,$exp}</add></set><set name="whole">{$z}</set></else></if>
     <else><if><ge>{$leading,$exp}</ge><set name="leading"><sub>{$leading,$exp}</sub></set>
       <else><set name="exponent"><sub>{$exp,$leading}</sub></set>
         <if><gt>{$exp,ir:lit(309)}</gt>{$infinity}</if><if><gt>{$whole,ir:lit(309)}</gt>{$infinity}</if>
         <set name="whole"><add>{$whole,$exp}</add></set><set name="leading">{$z}</set></else></if></else>
   </if>
   <!-- Bias the decimal point by 400 to keep scale arithmetic unsigned. -->
   <let name="point">{ir:lit(400)}</let>
   <if><ge>{$whole,$leading}</ge><let name="shift"><sub>{$whole,$leading}</sub></let>
     <if><gt>{ir:reg('shift'),ir:lit(309)}</gt>{$infinity}</if><set name="point"><add>{$point,ir:reg('shift')}</add></set>
     <else><let name="shift"><sub>{$leading,$whole}</sub></let>
       <if><gt>{ir:reg('shift'),ir:lit(324)}</gt>{$zero}</if><set name="point"><sub>{$point,ir:reg('shift')}</sub></set></else>
   </if>
   <set name="saved"><add>{$saved,ir:lit(400)}</add></set>
   <if><not>{ir:reg('track')}</not>{radix:short($single)}</if>
   <if><not>{$num}</not><set name="num">{ir:call('lex_unsigned_limbs',ir:reg('short'))}</set></if>
   <let name="den">{ir:call('lex_unsigned_limbs',$one)}</let>
   <while><lt>{$saved,$point}</lt><set name="num">{ir:call('limb_scale',($num,$ten,$z))}</set><set name="saved"><add>{$saved,$one}</add></set></while>
   <if><gt>{$saved,$point}</gt>
     <let name="shift"><sub>{$saved,$point}</sub></let>
     <let name="chunks"><div>{ir:reg('shift'),ir:lit(7)}</div></let><let name="top">{$one}</let>
     <set name="i"><mod>{ir:reg('shift'),ir:lit(7)}</mod></set>
     <while>{$i}<set name="top"><mul>{ir:reg('top'),$ten}</mul></set><set name="i"><sub>{$i,$one}</sub></set></while>
     <while><lt>{$i,ir:reg('chunks')}</lt>{$next}<write><add>{$den,$i}</add>{$z}</write></while>
     {$next}<write><add>{$den,$i}</add>{ir:reg('top')}</write><write>{$den,$i}</write>
   </if>
   <let name="field">{ir:lit($bias)}</let>
   <if><ge>{$cmp,$one}</ge>
     <while>{$one}<set name="den">{ir:call('limb_scale',($den,$two,$z))}</set>
       <if><lt>{$cmp,$one}</lt><set name="den">{ir:call('limb_half',$den)}</set><break/></if>
       <set name="field"><add>{$field,$one}</add></set><if><eq>{$field,$max}</eq>{$infinity}</if></while>
     <else><while><and><gt>{$field,$one}</gt><lt>{$cmp,$one}</lt></and>{$double-num}
       <set name="field"><sub>{$field,$one}</sub></set></while></else>
   </if>
   <if><ge>{$cmp,$one}</ge>{$subtract}<else><set name="field">{$z}</set></else></if>
   <let name="upper">{$z}</let><let name="middle">{$z}</let><let name="low">{$z}</let><set name="i">{$z}</set>
   <while><lt>{$i,ir:lit($p)}</lt>{$next,$double-num}<let name="bit"><ge>{$cmp,$one}</ge></let>
     <if>{$bit,$subtract}</if>
     <set name="upper"><add><mul>{$hi,$two}</mul><div>{$mid,ir:lit(32768)}</div></add></set>
     <set name="middle"><add><mul><mod>{$mid,ir:lit(32768)}</mod>{$two}</mul><div>{$low,ir:lit(32768)}</div></add></set>
     <set name="low"><add><mul><mod>{$low,ir:lit(32768)}</mod>{$two}</mul>{$bit}</add></set>
   </while>
   {$double-num}<let name="round">{$cmp}</let>
   <let name="up"><and>{ir:reg('round')}<not><and><eq>{ir:reg('round'),$one}</eq>
     <not><add>{ir:reg('sticky')}<mod>{$low,$two}</mod></add></not></and></not></and></let>
   <if>{ir:reg('up')}
     <set name="low"><add>{$low,$one}</add></set>
     <if><eq>{$low,ir:lit(65536)}</eq><set name="low">{$z}</set><set name="middle"><add>{$mid,$one}</add></set>
       <if><eq>{$mid,ir:lit(65536)}</eq><set name="middle">{$z}</set><set name="upper"><add>{$hi,$one}</add></set></if></if>
   </if>
   <let name="order">{$one}</let>
   {if ($single) then () else <if>{ir:reg('track')}
     <if><not><and><eq>{ir:read($num,0),$one}</eq><not><add>{ir:read($num,1),ir:reg('sticky')}</add></not></and></not>
       <set name="order"><mul>{$two}<eq>{ir:reg('up'),$negative}</eq></mul></set></if></if>}
   {radix:finish($single,$field,$hi,$mid,$low,$negative,ir:reg('order'))}
 </function>)
};

(: Direction of the discarded remainder distinguishes equality from a value
 : strictly between adjacent doubles. Return 3 for an unordered pair. :)
declare function radix:comparison() {
 let $a:=ir:val('f64',(),ir:reg('rounded')),$b:=ir:val('f64',(),ir:reg('bits')),
     $order:=ir:reg('order')
 return <function name="decimal_ieee_order" params="text bits reverse" scratch="local">
   <if>{fp:binary('value_not_equal',$b,$b)?value}<return>{ir:lit(3)}</return></if>
   <let name="rounded"><alloc>{ir:lit(3)}</alloc></let>
   <set name="rounded">{ir:call('lex_f64_into',($a?value,ir:reg('text'),ir:lit(1)))}</set>
   <let name="order">{ir:read($a?value,2)}</let>
   <if>{fp:binary('value_less',$a,$b)?value}<set name="order">{ir:lit(0)}</set></if>
   <if>{fp:binary('value_greater',$a,$b)?value}<set name="order">{ir:lit(2)}</set></if>
   <if>{ir:reg('reverse')}<return><sub>{ir:lit(2),$order}</sub></return></if><return>{$order}</return>
 </function>
};
