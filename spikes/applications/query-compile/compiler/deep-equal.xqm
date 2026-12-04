module namespace d="urn:sxml:compiler:deep-equal";
import module namespace cal="urn:sxml:compiler:calendar" at "calendar.xqm";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";
import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";

declare function d:bool($v){ir:val('bool',(),$v)};
declare function d:rows($name,$n,$m,$test) {
 let $out:=$name||'same',$index:=$name||'row',$i:=ir:reg($index),$pair:=$test($i)
 return ir:val('bool',(<let name="{$out}"><eq>{$n,$m}</eq></let>,<let name="{$index}">{ir:lit(0)}</let>,
   <while><and>{ir:reg($out)}<lt>{$i,$n}</lt></and><set name="{$index}"><add>{$i,ir:lit(1)}</add></set>
     {$pair?steps}<set name="{$out}">{$pair?value}</set></while>),ir:reg($out))
};
declare function d:equal($a,$b,$name,$interface,$seen) {
 let $l:=$a?type,$r:=$b?type,$x:=$a?value,$y:=$b?value,$next:=$name||'m',
     $left:=$interface/record[@name=$l],$right:=$interface/record[@name=$r]
 return if ($l='#function' or $r='#function') then error((),'Function comparison needs XDM function identity')
 else if (($l,$r)='seq:#empty') then d:bool(<eq>{s:size($a),s:size($b)}</eq>)
 else if (starts-with($l,'seq:') or starts-with($r,'seq:')) then
   d:rows($name,s:size($a),s:size($b),function($i){d:equal(s:at($a,$i),s:at($b,$i),$next,$interface,$seen)})
 else if (v:is($l)) then v:dispatch($name||'left',$a,'bool',function($one){d:equal($one,$b,$next,$interface,$seen)})
 else if (v:is($r)) then v:dispatch($name||'right',$b,'bool',function($one){d:equal($a,$one,$next,$interface,$seen)})
 else if (starts-with($l,'array:') and starts-with($r,'array:')) then
   d:rows($name,ir:read($x,0),ir:read($y,0),function($i){
     d:equal(ir:val(ir:member($l),(),<index>{$x,$i}</index>),
             ir:val(ir:member($r),(),<index>{$y,$i}</index>),$next,$interface,$seen)})
 else if ($left/@element or $right/@element or ($l,$r)='#opaque-map') then error((),'Structural comparison requires a materialized node or map layout')
 else if ($l=('#node','#document') and $r=('#node','#document')) then d:bool(ir:call('node_equal',($x,$y,<string value=""/>)))
 else if ($l=('string','#atomized-node','#uri','#ncname','#untyped') and $r=('string','#atomized-node','#uri','#ncname','#untyped')) then
    d:bool(ir:eq('string',if ($l='#atomized-node') then ir:read(ir:read($x,0),5) else $x,
                 if ($r='#atomized-node') then ir:read(ir:read($y,0),5) else $y))
 else if (m:is-table($l) and m:is-table($r) and m:key($l) ne m:key($r) and
          (v:is(m:key($l)) or v:is(m:key($r))) and exists(v:join((m:key($l),m:key($r))))) then
   let $key:=v:join((m:key($l),m:key($r))),$lhs:=m:widen($a,$key,m:item($l)),$rhs:=m:widen($b,$key,m:item($r)),
       $eq:=d:equal(ir:use($lhs),ir:use($rhs),$next,$interface,$seen)
   return map:put($eq,'steps',($lhs?steps,$rhs?steps,$eq?steps))
 else if (m:is-table($l) and m:is-table($r) and m:key($l) ne m:key($r)) then d:bool(<and><not>{ir:read($x,0)}</not><not>{ir:read($y,0)}</not></and>)
 else if (m:is-table($l) and m:is-table($r)) then
   d:rows($name,ir:read($x,0),ir:read($y,0),function($i){
     let $key:=$name||'key',$pair:=$name||'pair',$match:=$name||'match',$out:=$name||'value',
         $v:=d:equal(ir:val(m:item($l),(),ir:read(ir:reg($pair),1)),
              ir:val(m:item($r),(),ir:read(<index>{$y,ir:reg($match)}</index>,1)),$next,$interface,$seen)
     return ir:val('bool',(<let name="{$pair}"><index>{$x,$i}</index></let>,
       <let name="{$key}">{ir:read(ir:reg($pair),0)}</let>,
       <let name="{$match}">{ir:call(m:symbol('table_find',m:key($l)),($y,ir:reg($key)))}</let>,<let name="{$out}">{ir:lit(0)}</let>,
       <if>{ir:reg($match),$v?steps}<set name="{$out}">{$v?value}</set></if>),ir:reg($out))})
 else if ($left and $right) then
   if (not(deep-equal(sort($left/field/@name/string()),sort($right/field/@name/string())))) then d:bool(ir:lit(0))
   else if (($l||'/'||$r)=$seen) then error((),'Recursive record equality requires a recursive comparison function')
   else let $out:=$name||'record'
        return ir:val('bool',(<let name="{$out}">{ir:lit(1)}</let>,for $f at $i in $left/field
          let $j:=index-of($right/field/@name/string(),string($f/@name)),
              $v:=d:equal(ir:val(string($f/@type),(),ir:read($x,$i - 1)),ir:val(string($right/field[$j]/@type),(),ir:read($y,$j - 1)),
                        $next||$i,$interface,($seen,$l||'/'||$r))
          return <if>{ir:reg($out),$v?steps}<set name="{$out}">{$v?value}</set></if>),ir:reg($out))
 else if (($left and m:is-table($r)) or ($right and m:is-table($l))) then error((),'Mixed map layouts require a shared key projection')
 else if ($l=$cal:types and $r=$cal:types and cal:matches($l,$r)) then d:bool(<eq><compare-words>{$x,$y,ir:lit(4)}</compare-words>{ir:lit(1)}</eq>)
 else if ($l=$r and $l='#qname') then d:bool(ir:eq('#qname',$x,$y))
 else if ($l=$r and $l=('bool','u32','string')) then d:bool(ir:eq($l,$x,$y))
 else if ($l=('u32','f32','f64') and $r=('u32','f32','f64')) then
   (: Every binary32 and unsigned boundary word is exactly representable in binary64.
    : XPath 4.0 equality here must distinguish 16777217 from binary32 16777216. :)
   let $eq:=<fp-kernel format="bool"><fp-op op="value_equal" format="f64">{
        for $v in ($a,$b) return <fp-cast format="f64">{fp:operand($v,'f64')}</fp-cast>
      }</fp-op></fp-kernel>,$nan:=function($v) {
     if ($v?type='u32') then ir:lit(0) else fp:binary('value_not_equal',$v,$v)?value}
   return d:bool(<not><and><not>{$eq}</not><not><and>{$nan($a),$nan($b)}</and></not></and></not>)
 else d:bool(ir:lit(0))
};
