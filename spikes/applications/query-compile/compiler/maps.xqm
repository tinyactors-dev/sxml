module namespace m="urn:sxml:compiler:maps";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";

declare function m:imports($i) {
 let $f:=$i/function[@name=$i/@entry]
 return if ($i/maps/@native='host') then (
   if (starts-with(string(($i/@input,$f/@params)[1]),'map:')) then 'app_map_entries' else (),
   if (starts-with($f/@result,'map:')) then 'app_map_create' else ()) else ()
};
declare function m:has-map($type,$i,$seen) {
 if (starts-with($type,'map:')) then true()
 else if ($type=$seen) then false()
 else if (contains($type,':')) then m:has-map(ir:member($type),$i,$seen)
 else some $field in $i/record[@name=$type]/field satisfies m:has-map(string($field/@type),$i,($seen,$type))
};
declare function m:declaration($name) {
 if ($name=('app_map_entries','app_map_create')) then
   'uint32_t '||$name||'(uint32_t *words, uint32_t capacity, uint32_t value);'
 else error((),'Unknown boundary map import')
};

(: A table is a vector of pointers to immutable (string key, value) pairs.
 : map:put copies only its pointer vector. The input table stays valid. :)
declare function m:operation($n,$fn,$args) {
 let $t:=$args[1]?type,$item:=ir:member($t),$values:=$args?value,$types:=$args?type,
     $steps:=$args?steps,$key:=deep-equal(tail($types),'string')
 return if ($fn='map:size' and count($args)=1) then ir:bind($n,'u32',$steps,ir:read($values[1],0))
 else if ($fn='map:keys' and count($args)=1) then ir:bind($n,'seq:string',$steps,ir:call('table_keys',$values))
 else if ($fn='map:put' and count($args)=3 and $types[2]='string') then
   let $target:=if ($item='#empty') then $types[3] else $item,
       $v:=s:as($n,$args[3],$target)
   return ir:bind($n,'map:'||$target,($args[1]?steps,$args[2]?steps,$v?steps),
      ir:call('table_put',($values[1],$values[2],$v?value,ir:lit(0))))
 else if ($fn='map:remove' and count($args)=2 and $types[2]=('string','seq:string','seq:#empty')) then
   let $keys:=s:as($n,$args[2],'seq:string')
   return ir:bind($n,$t,($args[1]?steps,$keys?steps),ir:call('table_remove',($values[1],$keys?value)))
 else if ($fn='map:contains' and $key) then ir:bind($n,'bool',$steps,<ne>{ir:call('table_find',$values),ir:lit(0)}</ne>)
 else if ($fn='map:get' and $key) then ir:bind($n,if (starts-with($item,'seq:')) then $item else 'seq:'||$item,
   $steps,ir:call('table_get',($values,ir:lit(xs:integer(starts-with($item,'seq:'))))))
 else error((),'Unsupported '||$fn||' for '||string-join($types,', '))
};

declare function m:values($n,$table,$interface) {
 let $item:=ir:member($table?type)
 return if ($item='#empty') then ir:val('seq:#empty',$table?steps,$table?value)
 else s:iterate($n,'map',ir:val('seq:#pair',$table?steps,$table?value),function($pair,$pos,$size) {
   ir:val($item,(),ir:read($pair?value,1))
 },$interface)
};
