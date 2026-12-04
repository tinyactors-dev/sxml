module namespace ir="urn:sxml:compiler:word-ir";
declare function ir:reg($name) { <register name="{$name}"/> };
declare function ir:lit($n) { <literal value="{$n}"/> };
declare function ir:read($p,$offset) { <read>{if ($offset instance of xs:integer and $offset=0) then $p else <add>{$p,if ($offset instance of element()) then $offset else ir:lit($offset)}</add>}</read> };
declare function ir:val($t,$s,$v) { map{'type':$t,'steps':$s,'value':$v} };
declare function ir:use($v) { map:put($v,'steps',()) };
declare function ir:local($n,$suffix) { 'r'||generate-id($n)||$suffix };
declare function ir:bind($n,$t,$steps,$e) {
 let $v:=ir:local($n,'') return ir:val($t,($steps,<let name="{$v}">{$e}</let>),ir:reg($v))
};
declare function ir:call($name,$arguments) { <call name="{$name}">{$arguments}</call> };
declare function ir:require($value,$type) {
 if ($type='' or $type=$value?type) then $value
 else if ($value?type='#error') then map:put($value,'type',$type)
 else error((),'Required '||$type||', got '||$value?type)
};
declare function ir:member($type) { substring-after($type,':') };
declare function ir:record($n,$type,$args,$vector) {
 let $p:=ir:local($n,'p'), $cells:=(if ($vector) then ir:lit(count($args)) else (),$args?value)
 return ir:val($type,($args?steps,<let name="{$p}"><alloc>{ir:lit(count($cells))}</alloc></let>,
   for $v at $i in $cells return <write><add>{ir:reg($p),ir:lit($i - 1)}</add>{$v}</write>),ir:reg($p))
};
declare function ir:eq($type,$a,$b) {
 if ($type='string') then ir:call('string_eq',($a,$b))
 else if ($type='#qname') then <and>{for $i in (0,1) return ir:eq('string',ir:read($a,$i),ir:read($b,$i))}</and>
 else if ($type=('u32','bool')) then <eq>{$a,$b}</eq> else error((),'Unsupported comparison: '||$type)
};
