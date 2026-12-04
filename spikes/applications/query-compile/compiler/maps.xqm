module namespace m="urn:sxml:compiler:maps";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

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
 else if ($fn='map:put' and deep-equal(tail($types),('string',$item))) then ir:bind($n,$t,$steps,ir:call('table_put',($values,ir:lit(0))))
 else if ($fn='map:contains' and $key) then ir:bind($n,'bool',$steps,<ne>{ir:call('table_find',$values),ir:lit(0)}</ne>)
 else if ($fn='map:get' and $key) then ir:bind($n,if (starts-with($item,'seq:')) then $item else 'seq:'||$item,
   $steps,ir:call('table_get',($values,ir:lit(xs:integer(starts-with($item,'seq:'))))))
 else error((),'Unsupported '||$fn||' for '||string-join($types,', '))
};
