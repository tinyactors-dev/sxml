module namespace fmt="urn:sxml:compiler:ieee-text";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

declare function fmt:scale($name,$factor) {
 <set name="{$name}">{ir:call('limb_scale',(ir:reg($name),$factor,ir:lit(0)))}</set>
};

(: Compute decimal digits of the positive finite magnitude. The two margins
 : are exact distances to its rounding midpoints. The lower interval is
 : narrower at a normal power of two, except at the normal/subnormal join.
 : Digits, rounding and midpoint inclusivity use only integer arithmetic. :)
declare function fmt:digits() {
 let $r:=ir:reg('r'),$s:=ir:reg('s'),$below:=ir:reg('below'),$above:=ir:reg('above'),
     $field:=ir:reg('field'),$low:=ir:reg('low'),$high:=ir:reg('high'),$unit:=ir:reg('unit'),
     $zero:=ir:lit(0),$one:=ir:lit(1),$two:=ir:lit(2),$ten:=ir:lit(10),
     $exponent:=ir:reg('exponent'),$shift:=ir:reg('shift'),$factor:=ir:reg('factor'),
     $places:=ir:reg('places'),$digit:=ir:reg('digit'),$out:=ir:reg('out'),
     $gap:=ir:reg('gap'),$length:=ir:reg('length'),$i:=ir:reg('i'),
     $new:=function($value){ir:call('limb_new',($value,ir:lit(50)))},
     $cmp:=function($a,$b){ir:call('limb_compare',($a,$b))},
     $tenfold:=for $name in ('r','below','above') return fmt:scale($name,$ten)
 return <function name="shortest_digits" params="out high low field unit bias single" scratch="local">
   <let name="even"><not><mod>{$low,$two}</mod></not></let>
   <let name="below">{$new($two)}</let><let name="above">{$new($two)}</let>
   <if><and><gt>{$field,$one}</gt><and><not>{$high}</not><not>{$low}</not></and></and><write><add>{$below,$one}</add>{$one}</write></if>
   <if>{$field}<set name="high"><add>{$high,$unit}</add></set><else><set name="field">{$one}</set></else></if>
   <if>{ir:reg('single')}<set name="high"><add>{$high,$low}</add></set></if>
   <let name="r">{$new($high)}</let>
   <if><not>{ir:reg('single')}</not>{for $weight in (16777216,65536,256,1) return
       <set name="r">{ir:call('limb_scale',($r,ir:lit(256),<mod><div>{$low,ir:lit($weight)}</div>{ir:lit(256)}</mod>))}</set>}</if>
   {fmt:scale('r',ir:lit(4))}
   <let name="s">{$new(ir:lit(4))}</let>
   <let name="shift">{$zero}</let>
   <if><ge>{$field,ir:reg('bias')}</ge><set name="shift"><sub>{$field,ir:reg('bias')}</sub></set>
     <else><set name="shift"><sub>{ir:reg('bias'),$field}</sub></set></else></if>
   <while>{$shift}<let name="factor">{$one}</let>
     <if><ge>{$shift,ir:lit(8)}</ge><set name="shift"><sub>{$shift,ir:lit(8)}</sub></set><set name="factor">{ir:lit(256)}</set>
       <else><while>{$shift}<set name="factor"><mul>{$factor,$two}</mul></set><set name="shift"><sub>{$shift,$one}</sub></set></while></else></if>
     <if><ge>{$field,ir:reg('bias')}</ge>{for $name in ('r','below','above') return fmt:scale($name,$factor)}
       <else>{fmt:scale('s',$factor)}</else></if>
   </while>
   <let name="exponent">{ir:lit(400)}</let>
   <while><ge>{$cmp($r,$s),$one}</ge>{fmt:scale('s',$ten)}<set name="exponent"><add>{$exponent,$one}</add></set></while>
   <while><lt>{$cmp($r,$s),$one}</lt>{$tenfold}<set name="exponent"><sub>{$exponent,$one}</sub></set></while>
   <let name="gap">{$new($zero)}</let><let name="places">{$zero}</let>
   <while>{$one}<let name="digit">{$zero}</let>
     <while><ge>{$cmp($r,$s),$one}</ge><set name="r">{ir:call('limb_subtract',($r,$s))}</set>
       <set name="digit"><add>{$digit,$one}</add></set></while>
     <let name="length">{ir:read($s,0)}</let><write>{$gap,$length}</write><copy-words>{$gap,$s,$length}</copy-words>
     <set name="gap">{ir:call('limb_subtract',($gap,$r))}</set>
     <let name="order">{$cmp($r,$gap)}</let>
     <let name="up"><gt><add>{ir:reg('order'),<and><eq>{ir:reg('order'),$one}</eq><mod>{$digit,$two}</mod></and>}</add>{$one}</gt></let>
     <let name="bound">{$cmp($r,$below)}</let>
     <if>{ir:reg('up')}<set name="bound">{$cmp($gap,$above)}</set></if>
     <set name="places"><add>{$places,$one}</add></set>
     <write><add>{$out,$places}</add><add>{$digit,ir:lit(48)}</add></write>
     <if><le>{ir:reg('bound'),ir:reg('even')}</le>
       <if>{ir:reg('up')}<let name="i">{$places}</let>
         <while>{$i}<let name="cp">{ir:read($out,$i)}</let><if><lt>{ir:reg('cp'),ir:lit(57)}</lt>
           <write><add>{$out,$i}</add><add>{ir:reg('cp'),$one}</add></write><break/></if>
           <set name="i"><sub>{$i,$one}</sub></set></while>
         <if>{$i}<set name="places">{$i}</set><else><set name="places">{$one}</set>
           <write><add>{$out,$one}</add>{ir:lit(49)}</write><set name="exponent"><add>{$exponent,$one}</add></set></else></if></if>
       <break/></if>{$tenfold}
   </while><write>{$out,$places}</write><return>{$exponent}</return>
 </function>
};

declare function fmt:render() {
 let $digits:=ir:reg('digits'),$exponent:=ir:reg('exponent'),$decimal:=ir:reg('decimal'),
     $length:=ir:reg('length'),$out:=ir:reg('out'),$used:=ir:reg('used'),$i:=ir:reg('i'),
     $one:=ir:lit(1),$zero:=ir:lit(0),$bias:=ir:lit(400),
     $append:=function($cp){(<set name="used"><add>{$used,$one}</add></set>,<write><add>{$out,$used}</add>{$cp}</write>)},
     $next:=<set name="i"><add>{$i,$one}</add></set>,
     $remaining:=<while><lt>{$i,$length}</lt>{$next,$append(ir:read($digits,$i))}</while>
 return <function name="format_digits" params="digits exponent negative decimal">
   <let name="length">{ir:read($digits,0)}</let>
   <let name="scientific"><and><not>{$decimal}</not><not><and><ge>{$exponent,ir:lit(394)}</ge><lt>{$exponent,ir:lit(406)}</lt></and></not></and></let>
   <let name="capacity"><add>{$length,ir:lit(10)}</add></let>
   <if><not>{ir:reg('scientific')}</not><if><lt>{$exponent,$bias}</lt>
     <set name="capacity"><add>{ir:reg('capacity')}<sub>{$bias,$exponent}</sub></add></set>
     <else><if><gt><sub>{$exponent,$bias}</sub>{$length}</gt><set name="capacity"><add><sub>{$exponent,$bias}</sub>{ir:lit(5)}</add></set></if></else></if></if>
   <let name="out"><alloc>{ir:reg('capacity')}</alloc></let><let name="used">{$zero}</let><let name="i">{$zero}</let>
   <if>{ir:reg('negative'),$append(ir:lit(45))}</if>
   <if>{ir:reg('scientific'),$append(ir:read($digits,1)),$append(ir:lit(46))}
     <set name="i">{$one}</set><if><eq>{$length,$one}</eq>{$append(ir:lit(48))}</if>
     {$remaining,$append(ir:lit(69))}<let name="power">{$zero}</let>
     <if><lt>{$exponent,$bias}</lt>{$append(ir:lit(45))}<set name="power"><sub>{$bias,$exponent}</sub></set>
       <else><set name="power"><sub>{$exponent,$bias}</sub></set></else></if>
     <let name="suffix">{ir:call('word_decimal',ir:reg('power'))}</let>
     <copy-words><add>{$out,$used}</add>{ir:reg('suffix'),ir:read(ir:reg('suffix'),0)}</copy-words>
     <set name="used"><add>{$used,ir:read(ir:reg('suffix'),0)}</add></set>
     <else><if><lt>{$exponent,$bias}</lt>{$append(ir:lit(48)),$append(ir:lit(46))}
       <let name="zeros"><sub>{ir:lit(399),$exponent}</sub></let>
       <while>{ir:reg('zeros'),$append(ir:lit(48))}<set name="zeros"><sub>{ir:reg('zeros'),$one}</sub></set></while>
       <else><let name="whole"><sub>{$exponent,ir:lit(399)}</sub></let>
         <while><lt>{$i,ir:reg('whole')}</lt>{$next}<if><le>{$i,$length}</le>{$append(ir:read($digits,$i))}
           <else>{$append(ir:lit(48))}</else></if></while>
         <if><lt>{$i,$length}</lt>{$append(ir:lit(46))}</if></else></if>{$remaining}</else>
   </if><write>{$out,$used}</write><return>{$out}</return>
 </function>
};

declare function fmt:entry($single) {
 let $bits:=ir:reg('bits'),$high:=ir:reg('high'),$low:=ir:reg('low'),$field:=ir:reg('field'),
     $unit:=if ($single) then 8388608 else 1048576,$size:=if ($single) then 256 else 2048,
     $zero:=ir:lit(0),$negative:=ir:reg('negative'),$dec:=ir:reg('decimal'),$digits:=ir:reg('digits')
 return <function name="format_{if ($single) then 'f32' else 'f64'}" params="bits decimal">
   <let name="high">{if ($single) then $bits else ir:read($bits,1)}</let>
   <let name="negative"><div>{$high,ir:lit(2147483648)}</div></let>
   <let name="field"><mod><div>{$high,ir:lit($unit)}</div>{ir:lit($size)}</mod></let>
   <let name="low">{if ($single) then <mod>{$high,ir:lit($unit)}</mod> else ir:read($bits,0)}</let>
   <set name="high">{if ($single) then $zero else <mod>{$high,ir:lit($unit)}</mod>}</set>
   <if><eq>{$field,ir:lit($size - 1)}</eq><if>{$dec}<return><fail>{ir:lit(157)}</fail></return></if>
     <if><not><and><not>{$high}</not><not>{$low}</not></and></not><return><string value="NaN"/></return></if>
     <if>{$negative}<return><string value="-INF"/></return></if><return><string value="INF"/></return></if>
   <if><and><not>{$field}</not><and><not>{$high}</not><not>{$low}</not></and></and>
     <if><and>{$negative}<not>{$dec}</not></and><return><string value="-0"/></return></if><return><string value="0"/></return></if>
   <let name="digits"><alloc>{ir:lit(if ($single) then 10 else 18)}</alloc></let>
   <let name="exponent">{ir:call('shortest_digits',($digits,$high,$low,$field,ir:lit($unit),ir:lit(if ($single) then 150 else 1075),ir:lit(xs:integer($single))))}</let>
   <return>{ir:call('format_digits',($digits,ir:reg('exponent'),$negative,$dec))}</return>
 </function>
};
