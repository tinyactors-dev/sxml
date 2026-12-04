module namespace dec="urn:sxml:compiler:decimal";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";

declare function dec:integer-literal($value,$steps) {
 if ($value ge 0 and $value le 4294967295) then ir:val('u32',$steps,ir:lit($value))
 else ir:val('#integer',$steps,<string value="{$value}"/>)
};
declare function dec:text($v) {
 if ($v?type=('#integer','#decimal')) then $v?value
 else if ($v?type='u32') then ir:call('word_decimal',$v?value)
 else error((),'Expected an exact decimal operand')
};
declare function dec:compare($op,$a,$b) {
 let $left:=dec:text($a),$right:=dec:text($b)
 return if ($op=('eq','ne')) then
   let $eq:=ir:call('string_eq',($left,$right)) return if ($op='eq') then $eq else <not>{$eq}</not>
 else element {$op} {ir:call('decimal_compare',($left,$right)),ir:lit(1)}
};
declare function dec:compare-ieee($op,$a,$b) {
 let $floating-left:=$a?type=('f32','f64'),
     $real:=if ($floating-left) then $a else $b,$exact:=if ($floating-left) then $b else $a,
     $reverse:=$floating-left ne ($op=('gt','ge')),
     $order:=ir:call('decimal_ieee_order',(dec:text($exact),fp:convert($real,'f64')?value,ir:lit(xs:integer($reverse))))
 return if ($op=('eq','ne')) then element {$op} {$order,ir:lit(1)}
   else if ($op=('lt','gt')) then <eq>{$order,ir:lit(0)}</eq>
   else <le>{$order,ir:lit(1)}</le>
};
