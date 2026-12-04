module namespace op="urn:sxml:compiler:operators";
import module namespace cal="urn:sxml:compiler:calendar" at "calendar.xqm";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";
import module namespace dec="urn:sxml:compiler:decimal" at "decimal.xqm";
import module namespace cast="urn:sxml:compiler:casts" at "casts.xqm";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";

declare variable $op:comparison:=map{'value_equal':'eq','value_not_equal':'ne','value_less':'lt',
  'value_greater':'gt','value_less_or_equal':'le','value_greater_or_equal':'ge'};
declare variable $op:arithmetic:=map{'plus':'add','minus':'sub','multiply':'mul',
  'integer_divide':'div','idiv':'div','modulo':'mod'};

(: Mixed primitive values carry the tag at runtime. Statically incompatible
 : pairs in a possible branch raise the XDM error only when reached. :)
declare function op:mixed($n,$name,$l,$r,$type) {
 if (v:is($l?type)) then v:dispatch(ir:local($n,'leftOperand'),$l,$type,function($one){op:mixed($n,$name,$one,$r,$type)})
 else if (v:is($r?type)) then v:dispatch(ir:local($n,'rightOperand'),$r,$type,function($one){op:mixed($n,$name,$l,$one,$type)})
 else if ($l?type=($fp:numbers,$v:exact) and $r?type=($fp:numbers,$v:exact)) then
   v:convert(document{<number/>}/*,op:scalar($n,$name,$l,$r),$type)
 else ir:bind($n,$type,(),<fail>{ir:lit(100)}</fail>)
};

declare function op:scalar($n,$name,$l,$r) {
 let $cmp:=$op:comparison($name),$math:=$op:arithmetic($name),$types:=($l?type,$r?type),$args:=($l?value,$r?value)
 return if (($math or $name='divide') and (v:is($l?type) or v:is($r?type)) and
             (every $t in $types ! v:members(.) satisfies map:contains($v:tags,$t))) then
   let $members:=$types ! v:members(.),
       $possible:=for $a in v:members($l?type)[.=($fp:numbers,$v:exact)],$b in v:members($r?type)[.=($fp:numbers,$v:exact)]
           return if ($name=('integer_divide','idiv') and (some $t in ($a,$b) satisfies $t!='u32')) then '#integer'
                  else if (($a,$b)='f64') then 'f64' else if (($a,$b)='f32') then 'f32'
                  else if ($name='divide') then '#decimal'
                  else if (($a,$b)='#decimal') then '#decimal' else if (($a,$b)='#integer') then '#integer' else 'u32',
       $result:=(v:join($possible),'u32')[1],
       $out:=if ($members=('#node','#untyped') and $members=('bool',$fp:numbers,$v:exact))
             then error((),'Untyped arithmetic needs dynamic conversion')
             else op:mixed($n,$name,ir:use($l),ir:use($r),$result)
   return map:put($out,'steps',($l?steps,$r?steps,$out?steps))
 else if ($name=('is','is_not','precedes','follows','precedes_or_is','follows_or_is') and
   (every $t in $types satisfies $t=('#document','#node'))) then
   ir:bind($n,'bool',($l?steps,$r?steps),element {map{'is':'eq','is_not':'ne','precedes':'lt','follows':'gt','precedes_or_is':'le','follows_or_is':'ge'}($name)} {$args})
 else if ($cmp and (every $t in $types satisfies $t=('#document','#node','#atomized-node','#uri','#ncname','#untyped','string')) and
          not(every $t in $types satisfies $t='string')) then
     op:scalar($n,$name,s:string($n,$l),s:string($n,$r))
 else if ($cmp and $l?type=$cal:types and $r?type=$cal:types and cal:matches($l?type,$r?type)) then
   ir:bind($n,'bool',($l?steps,$r?steps),element {$cmp} {<compare-words>{$args,ir:lit(4)}</compare-words>,ir:lit(1)})
 else if ($cmp and (every $t in $types satisfies $t=$v:binary)) then
   ir:bind($n,'bool',($l?steps,$r?steps),element {$cmp} {ir:call('string_compare',$args),ir:lit(1)})
 else if ($name='divide' and (every $t in $types satisfies $t='u32')) then
   if ($r?value/self::literal[@value='0']) then ir:bind($n,'#error',($l?steps,$r?steps),<fail>{ir:lit(105)}</fail>)
   else ir:bind($n,'#decimal',($l?steps,$r?steps),ir:call('decimal_quotient',$args))
 else if ($types=$v:exact and (every $t in $types satisfies $t=($v:exact,'u32')) and
          $name=('divide','integer_divide','idiv','modulo')) then
   let $mode:=if ($name='divide') then 0 else if ($name='modulo') then 2 else 1,
       $type:=if ($mode=0 or ($mode=2 and $types='#decimal')) then '#decimal' else '#integer'
   return ir:bind($n,$type,($l?steps,$r?steps),ir:call('decimal_division',(dec:text($l),dec:text($r),ir:lit($mode))))
 else if ($types=('#integer','#decimal') and (every $t in $types satisfies $t=('#integer','#decimal','u32')) and
          ($cmp or $name=('plus','minus','multiply'))) then
   let $type:=if ($cmp) then 'bool' else if ($types='#decimal') then '#decimal' else '#integer'
   return ir:bind($n,$type,($l?steps,$r?steps),if ($cmp) then dec:compare($cmp,$l,$r)
     else if ($name='multiply') then ir:call('decimal_product',(dec:text($l),dec:text($r)))
     else ir:call('decimal_sum',(dec:text($l),dec:text($r),ir:lit(xs:integer($name='minus')))))
 else if ($types=('f32','f64') and $types=('#integer','#decimal')) then
   if ($cmp) then ir:bind($n,'bool',($l?steps,$r?steps),dec:compare-ieee($cmp,$l,$r))
   else let $format:=if ($types='f64') then 'f64' else 'f32',
            $operands:=for $v in ($l,$r) return if ($v?type=$format) then $v else cast:float(document{<operand/>}/*,$v,$format)
        return fp:binary($name,$operands[1],$operands[2])
 else if ($types=('f32','f64')) then fp:binary($name,$l,$r)
 else if ($l?type ne $r?type) then error((),'Incompatible operand types '||string-join($types,', '))
 else if ($cmp and $l?type=('u32','bool')) then ir:bind($n,'bool',($l?steps,$r?steps),element {$cmp} {$args})
 else if ($cmp=('eq','ne') and $l?type='#qname') then
   let $eq:=ir:eq('#qname',$l?value,$r?value)
   return ir:bind($n,'bool',($l?steps,$r?steps),if ($cmp='eq') then $eq else <not>{$eq}</not>)
 else if ($cmp and $l?type='#qname') then
   let $part:=function($i){ir:call('string_compare',for $v in $args return ir:read($v,$i))},
       $out:=ir:local($n,'nameOrder')
   return ir:bind($n,'bool',($l?steps,$r?steps,<let name="{$out}">{$part(0)}</let>,
     <if><eq>{ir:reg($out),ir:lit(1)}</eq><set name="{$out}">{$part(1)}</set></if>),
     element {$cmp} {ir:reg($out),ir:lit(1)})
 else if ($cmp and $l?type='string') then
   let $v:=if ($cmp=('eq','ne')) then ir:call('string_eq',$args) else ir:call('string_compare',$args)
   return ir:bind($n,'bool',($l?steps,$r?steps),
       if ($cmp='eq') then $v else if ($cmp='ne') then <not>{$v}</not> else element {$cmp} {$v,ir:lit(1)})
 else if ($math=('add','sub','mul') and $l?type='u32' and (every $a in $args satisfies exists($a/self::literal))) then
   let $a:=xs:integer($args[1]/@value),$b:=xs:integer($args[2]/@value)
   return dec:integer-literal(if ($math='add') then $a+$b else if ($math='sub') then $a - $b else $a*$b,($l?steps,$r?steps))
 else if ($math and $l?type='u32') then ir:bind($n,'u32',($l?steps,$r?steps),element {$math} {$args})
 else error((),'Unsupported '||$name||' on '||$l?type)
};

(: XPath 4.0 general comparisons convert untypedAtomic to the other
 : operand's primitive type. Numeric conversion retries with double on a
 : lexical error. Keeping the comparison inside each arm preserves decimal
 : precision without boxing a decimal-or-double result. :)
declare function op:untyped($n,$item,$other,$namespaces,$compare) {
 let $type:=$other?type,$cell:=document{<conversion/>}/*,
     $converted:=if ($type=$v:binary) then cast:binary($cell,$item,$type)
        else if ($type='bool') then cast:boolean-item($cell,$item,())
        else if ($type='#qname') then cast:qname($cell,$item,$namespaces,'cast')
        else if ($type='#uri') then cast:uri($cell,$item)
        else if ($type=('f32','f64')) then cast:float($cell,$item,$type)
        else if ($type=('u32',$v:exact)) then cast:decimal($cell,$item)
        else error((),'Unsupported untyped comparison conversion to '||$type),
     $result:=$compare($converted)
 return if ($type=('u32',$v:exact,'f32')) then
   let $error:=ir:local($cell,'conversionError'),$out:=ir:local($cell,'comparison'),
       $retry:=$compare(cast:float(document{<retry/>}/*,$item,'f64'))
   return ir:val('bool',(<let name="{$error}">{ir:lit(0)}</let>,<let name="{$out}">{ir:lit(0)}</let>,<protect error="{$error}">
     {$result?steps}<set name="{$out}">{$result?value}</set><handler>
       <if><eq>{ir:reg($error),ir:lit(112)}</eq>{$retry?steps}<set name="{$out}">{$retry?value}</set>
         <else><set name="{$out}"><fail>{ir:reg($error)}</fail></set></else></if>
     </handler></protect>),ir:reg($out))
 else $result
};

declare function op:compare($n,$name,$l,$r,$ns) {
 let $general:=starts-with($name,'general_'),$value:=replace($name,'^general_','value_'),
     $types:=($l?type,$r?type),$strings:=('string','#untyped','#ncname','#uri'),
     $nodes:=('#node','#document','#atomized-node'),
     $both:=function($members){every $t in $types satisfies $t=$members}
 return if ($types='#error') then ir:val('bool',($l?steps,$r?steps),ir:lit(0))
 else if (v:is($l?type)) then v:dispatch(ir:local($n,'comparedLeft'),$l,'bool',function($one){op:compare($n,$name,$one,$r,$ns)})
 else if (v:is($r?type)) then v:dispatch(ir:local($n,'comparedRight'),$r,'bool',function($one){op:compare($n,$name,$l,$one,$ns)})
 else if ($types=$nodes and ($general and (not($both(($nodes,$strings))) or $types='#uri'))) then
   let $left:=$l?type=$nodes,$node:=if ($left) then $l else $r,$text:=s:string($n,$node),
       $pair:=function($t){let $a:=map:put($text,'type',$t)
                 return if ($left) then op:compare($n,$name,$a,$r,$ns) else op:compare($n,$name,$l,$a,$ns)}
   return s:choice(document{<typedValue/>}/*,<lt>{ir:read(ir:read($node?value,0),0),ir:lit(4)}</lt>,
                   $pair('#untyped'),$pair('string'))
 else if ($general and $types='#untyped' and (not($both($strings)) or $types='#uri')) then
   if ($l?type='#untyped') then op:untyped($n,$l,$r,$ns,function($a){op:compare($n,$value,$a,$r,$ns)})
   else op:untyped($n,$r,$l,$ns,function($a){op:compare($n,$value,$l,$a,$ns)})
 else if ($both(($nodes,$strings)) or $both('bool') or $both(($fp:numbers,$v:exact))
         or $both($v:binary) or $both('#qname') or ($both($cal:types) and cal:matches($l?type,$r?type))) then
   op:scalar($n,$value,$l,$r)
 else ir:bind($n,'bool',($l?steps,$r?steps),<fail>{ir:lit(100)}</fail>)
};

declare function op:pair($n,$name,$l,$r,$ns) {
 if (starts-with($name,'general_') or starts-with($name,'value_')) then
   let $result:=op:compare($n,$name,ir:use($l),ir:use($r),$ns)
   return map:put($result,'steps',($l?steps,$r?steps,$result?steps))
 else op:scalar($n,$name,$l,$r)
};

declare function op:general($n,$name,$l,$r,$ns) {
 let $lt:=s:item($l?type),$rt:=s:item($r?type),
     $steps:=($l?steps,$r?steps),$out:=ir:local($n,'found'),$found:=ir:reg($out),
     $left:=ir:local($n,'left'),$right:=ir:local($n,'right'),$i:=ir:reg($left),$j:=ir:reg($right)
 return if (($lt,$rt)='#empty') then ir:val('bool',$steps,ir:lit(0))
 else if ($name='general_equal' and $lt='string' and $rt='string' and ($l?type,$r?type)='string') then
     ir:bind($n,'bool',$steps,ir:call('contains_string',if ($l?type='string') then ($r?value,$l?value) else ($l?value,$r?value)))
 else if ($name='general_equal' and $lt=$rt and $lt=('u32','bool','string')) then
     ir:bind($n,'bool',$steps,ir:call('any_equal',($l?value,ir:lit(xs:integer(starts-with($l?type,'seq:'))),
       $r?value,ir:lit(xs:integer(starts-with($r?type,'seq:'))),ir:lit(xs:integer($lt='string')))))
 else let $test:=op:compare($n,$name,s:at($l,$i),s:at($r,$j),$ns)
      return ir:val('bool',($steps,<let name="{$out}">{ir:lit(0)}</let>,<let name="{$left}">{ir:lit(0)}</let>,
        <while><and><not>{$found}</not><lt>{$i,s:size($l)}</lt></and><set name="{$left}"><add>{$i,ir:lit(1)}</add></set>
          <let name="{$right}">{ir:lit(0)}</let><while><and><not>{$found}</not><lt>{$j,s:size($r)}</lt></and>
            <set name="{$right}"><add>{$j,ir:lit(1)}</add></set>{$test?steps}<set name="{$out}">{$test?value}</set>
          </while></while>),$found)
};
declare function op:binary($n,$name,$l,$r,$ns) {
 let $general:=starts-with($name,'general_'),$steps:=($l?steps,$r?steps),
     $checked:=($steps,if (starts-with($l?type,'seq:') and $l?type!='seq:#empty') then
       <if><gt>{s:size($l),ir:lit(1)}</gt><let name="{ir:local($n,'leftCardinality')}"><fail>{ir:lit(100)}</fail></let></if> else ())
 return if (($l?type,$r?type)='#error') then ir:val('#error',$steps,ir:lit(0))
 else if (not(starts-with($l?type,'seq:') or starts-with($r?type,'seq:'))) then
     op:pair($n,$name,$l,$r,$ns)
 else if ($general) then op:general($n,$name,$l,$r,$ns)
 else if (($l?type,$r?type)='seq:#empty') then
     map:put(($l,$r)[?type='seq:#empty'][1],'steps',$checked)
 else let $v:=op:pair($n,$name,s:at($l,ir:lit(1)),s:at($r,ir:lit(1)),$ns),
          $out:=ir:local($n,'optional'),$p:=ir:reg($out),$ln:=s:size($l),$rn:=s:size($r)
      return ir:val('seq:'||$v?type,($checked,<let name="{$out}"><alloc>{ir:lit(2)}</alloc></let>,
         <write>{$p,ir:lit(0)}</write>,
         <if><and>{$ln,$rn}</and><if><eq>{$rn,ir:lit(1)}</eq>
           {$v?steps}<write>{$p,ir:lit(1)}</write><write><add>{$p,ir:lit(1)}</add>{$v?value}</write>
           <else><let name="{ir:local($n,'bad')}"><fail>{ir:lit(100)}</fail></let></else></if></if>),$p)
};
