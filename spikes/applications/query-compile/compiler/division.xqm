module namespace division="urn:sxml:compiler:division";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

declare function division:increment($name) {
 <set name="{$name}"><add>{ir:reg($name),ir:lit(1)}</add></set>
};

(: The long division operates on unsigned coefficients at a common scale.
 : The remainder before bringing down a digit is strictly below the divisor. :)
declare function division:library() {
 let $zero:=ir:lit(0),$one:=ir:lit(1),$ten:=ir:lit(10),$ascii:=ir:lit(48),
     $a:=ir:reg('a'),$b:=ir:reg('b'),$left:=ir:reg('left'),$right:=ir:reg('right'),
     $aw:=ir:reg('aw'),$bw:=ir:reg('bw'),$af:=ir:reg('af'),$bf:=ir:reg('bf'),
     $scale:=ir:reg('scale'),$rem:=ir:reg('rem'),$den:=ir:reg('den'),$cap:=ir:reg('capacity'),
     $digits:=ir:reg('digits'),$whole:=ir:reg('whole'),$n:=ir:reg('n'),$i:=ir:reg('i'),
     $sign:=ir:reg('negative'),$mode:=ir:reg('mode'),$out:=ir:reg('out'),$d:=ir:reg('digit'),
     $first:=ir:reg('first'),$precision:=ir:reg('precision'),$cut:=ir:reg('cut'),
     $nonzero:=<or><gt>{ir:read($rem,0),$one}</gt>{ir:read($rem,1)}</or>,
     $bytes:=<add>{ir:read($a,0),ir:read($b,0)}</add>,
     $is-negative:=function($v){<eq><index>{$v,$one}</index>{ir:lit(45)}</eq>},
     $at:=function($p,$offset){<add>{$p,$offset}</add>}
 return (
 <function name="decimal_precision" params="text whole fraction">
   <let name="n"><add>{$whole,ir:reg('fraction')}</add></let><let name="i">{$zero}</let>
   <while><lt>{$i,$n}</lt>{division:increment('i')}
     <if>{ir:call('decimal_column',(ir:reg('text'),$whole,$zero,$i))}
       <return><add><sub>{$n,$i}</sub>{$one}</add></return></if>
   </while><return>{$one}</return>
 </function>,
 <function name="decimal_next_digit" params="rem den digit">
   <set name="rem">{ir:call('limb_scale',($rem,$ten,$d))}</set><let name="q">{$zero}</let>
   <while>{ir:call('limb_compare',($rem,$den))}
     <set name="rem">{ir:call('limb_subtract',($rem,$den))}</set>{division:increment('q')}
   </while><return>{ir:reg('q')}</return>
 </function>,
 <function name="decimal_division" params="a b mode">
   <if>{ir:call('string_eq',($b,<string value="0"/>))}<return><fail>{ir:lit(105)}</fail></return></if>
   <if>{ir:call('string_eq',($a,<string value="0"/>))}<return>{$a}</return></if>
   <!-- The longest decimal spelling needs the point displacement, both
        coefficient lengths for precision, a sign, and rounding carry. -->
   <let name="out"><alloc><add><mul>{$bytes,ir:lit(2)}</mul>{ir:lit(40)}</add></alloc></let>
   <return>{ir:call('decimal_division_into',($out,$a,$b,$mode))}</return>
 </function>,
 <function name="decimal_division_into" params="out a b mode" scratch="local">
   <let name="left">{ir:call('decimal_abs',$a)}</let><let name="right">{ir:call('decimal_abs',$b)}</let>
   <let name="aw">{ir:call('decimal_whole_length',$left)}</let><let name="bw">{ir:call('decimal_whole_length',$right)}</let>
   <let name="af">{ir:call('decimal_fraction_length',($left,$aw))}</let><let name="bf">{ir:call('decimal_fraction_length',($right,$bw))}</let>
   <let name="scale">{$af}</let><if><gt>{$bf,$af}</gt><set name="scale">{$bf}</set></if>
   <let name="whole"><add>{$aw,$scale}</add></let><let name="denLength"><add>{$bw,$scale}</add></let>
   <let name="capacity"><add><div>{ir:reg('denLength'),ir:lit(7)}</div>{ir:lit(4)}</add></let>
   <let name="den">{ir:call('limb_new',($zero,$cap))}</let><let name="rem">{ir:call('limb_new',($zero,$cap))}</let>
   <let name="i">{$zero}</let>
   <while><lt>{$i,ir:reg('denLength')}</lt>{division:increment('i')}
     <set name="den">{ir:call('limb_scale',($den,$ten,ir:call('decimal_column',($right,$bw,$zero,$i))))}</set></while>
   <let name="precision">{$zero}</let>
   <if><not>{$mode}</not>
     <set name="precision"><add>{ir:call('decimal_precision',($left,$aw,$af)),ir:call('decimal_precision',($right,$bw,$bf))}</add></set>
     <if><lt>{$precision,ir:lit(34)}</lt><set name="precision">{ir:lit(34)}</set></if>
     <if><gt>{$precision,ir:lit(10000)}</gt><set name="precision">{ir:lit(10000)}</set></if>
   </if>
   <let name="digits"><alloc><add><add>{$whole,ir:reg('denLength')}</add><add>{$precision,ir:lit(5)}</add></add></alloc></let>
   <let name="first">{$zero}</let><let name="n">{$zero}</let>
   <while>{$one}
     <if><ge>{$n,$whole}</ge>
       <if><or>{$mode}<not>{$nonzero}</not></or><break/></if>
       <if><and>{$first}<ge><sub>{$n,$first}</sub>{$precision}</ge></and><break/></if>
     </if>
     {division:increment('n')}
     <let name="digit">{ir:call('decimal_next_digit',($rem,$den,ir:call('decimal_column',($left,$aw,$zero,$n))))}</let>
     <write>{$at($digits,$n),$d}</write><if><and>{$d}<not>{$first}</not></and><set name="first">{$n}</set></if>
   </while>
   <if><and>{$mode,$first}</and>
     <if><gt><add><sub>{$whole,$first}</sub>{$one}</add>{ir:lit(10000)}</gt><return><fail>{ir:lit(123)}</fail></return></if></if>
   <let name="negative">{$is-negative($a)}</let>
   <if><eq>{$mode,ir:lit(2)}</eq>
     <!-- Unpack the base-10^7 remainder directly, including fractional padding. -->
     <set name="whole">{$bw}</set><set name="n">{ir:reg('denLength')}</set><set name="i">{$n}</set>
     <let name="limb">{$zero}</let>
     <while>{$i}
       <if><not><mod><sub>{$n,$i}</sub>{ir:lit(7)}</mod></not>
         <let name="k"><add><div><sub>{$n,$i}</sub>{ir:lit(7)}</div>{$one}</add></let>
         <set name="limb">{$zero}</set><if><le>{ir:reg('k'),ir:read($rem,0)}</le>
           <set name="limb"><index>{$rem,ir:reg('k')}</index></set></if></if>
       <write>{$at($digits,$i)}<mod>{ir:reg('limb'),$ten}</mod></write>
       <set name="limb"><div>{ir:reg('limb'),$ten}</div></set><set name="i"><sub>{$i,$one}</sub></set>
     </while>
     <else><set name="negative"><ne>{$sign,$is-negative($b)}</ne></set></else>
   </if>
   <let name="carry">{$zero}</let>
   <if><and><not>{$mode}</not>{$first}</and>
     <let name="cut"><add>{$first,$precision}</add></let>
     <if><le>{$cut,$n}</le>
       <let name="guard">{ir:read($digits,$cut)}</let><let name="sticky">{$nonzero}</let>
       <set name="i">{$n}</set>
       <while><gt>{$i,$cut}</gt><if>{ir:read($digits,$i)}<set name="sticky">{$one}</set></if>
         <set name="i"><sub>{$i,$one}</sub></set></while>
       <set name="i"><sub>{$cut,$one}</sub></set>
       <set name="carry"><or><gt>{ir:reg('guard'),ir:lit(5)}</gt><and><eq>{ir:reg('guard'),ir:lit(5)}</eq>
         <or>{ir:reg('sticky')}<mod>{ir:read($digits,$i),ir:lit(2)}</mod></or></and></or></set>
       <set name="n">{$i}</set><while><and>{$i,ir:reg('carry')}</and>
         <let name="digit"><add>{ir:read($digits,$i),$one}</add></let>
         <write>{$at($digits,$i)}<mod>{$d,$ten}</mod></write><set name="carry"><eq>{$d,$ten}</eq></set>
         <set name="i"><sub>{$i,$one}</sub></set></while>
       <while><lt>{$n,$whole}</lt>{division:increment('n')}<write>{$at($digits,$n),$zero}</write></while>
     </if>
   </if>
   <!-- Render once into the caller's buffer. Suppress redundant zeros and the sign of zero. -->
   <set name="i">{$zero}</set><if><not>{ir:reg('carry')}</not>
     <while><lt><add>{$i,$one}</add>{$whole}</lt><if>{ir:read($digits,<add>{$i,$one}</add>)}<break/></if>{division:increment('i')}</while></if>
   <while><gt>{$n,$whole}</gt><if>{ir:read($digits,$n)}<break/></if><set name="n"><sub>{$n,$one}</sub></set></while>
   <if><and><eq><sub>{$n,$i}</sub>{$one}</eq><not>{ir:read($digits,$n)}</not></and>
     <if><not>{ir:reg('carry')}</not><set name="negative">{$zero}</set></if></if>
   <if><gt><add><sub>{$n,$i}</sub>{ir:reg('carry')}</add>{ir:lit(10000)}</gt><return><fail>{ir:lit(123)}</fail></return></if>
   <let name="pos">{$sign}</let><if>{$sign}<write>{$at($out,$one),ir:lit(45)}</write></if>
   <if>{ir:reg('carry'),division:increment('pos')}<write>{$at($out,ir:reg('pos')),ir:lit(49)}</write></if>
   <while><lt>{$i,$n}</lt>
     <if><eq>{$i,$whole}</eq>{division:increment('pos')}<write>{$at($out,ir:reg('pos')),ir:lit(46)}</write></if>
     {division:increment('i'),division:increment('pos')}<write>{$at($out,ir:reg('pos'))}<add>{ir:read($digits,$i),$ascii}</add></write>
   </while><write>{$out,ir:reg('pos')}</write><return>{$out}</return>
 </function>)
};
