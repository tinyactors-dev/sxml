module namespace dec="urn:sxml:compiler:decimal";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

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
