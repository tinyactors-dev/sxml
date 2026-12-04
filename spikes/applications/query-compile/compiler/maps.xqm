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
 if ($name=('app_map_entries','app_map_create','app_map_store')) then
   'uint32_t '||$name||'(uint32_t *words, uint32_t capacity, uint32_t value);'
 else error((),'Unknown boundary map import')
};

(: The provider receives the final immutable table, once per constructed map. :)
declare function m:publish($n,$v,$ctx) {
 let $maps:=$ctx?interface/maps,$native:=$maps/@internal-native='host-table',
     $js:=$maps/@internal-javascript='host-table'
 return if (not($native or $js)) then $v
 else let $name:=ir:local($n,'stored')
      return ir:val($v?type,($v?steps,<let name="{$name}"><map-store native="{$native}" javascript="{$js}">{$v?value}</map-store></let>),ir:reg($name))
};

declare function m:is-table($t) { starts-with($t,'map:') or starts-with($t,'kmap:') };
declare function m:item($t) { if (starts-with($t,'kmap:')) then ir:member(ir:member($t)) else ir:member($t) };
declare function m:key($t) { if (starts-with($t,'kmap:')) then substring-before(ir:member($t),':') else 'string' };
declare function m:type($key,$value) {
 if ($key='string') then 'map:'||$value else if ($key=('u32','bool','#qname')) then 'kmap:'||$key||':'||$value
 else error((),'Unsupported map key layout '||$key)
};
declare function m:symbol($name,$key) {
 $name||(if ($key='string') then '' else if ($key='#qname') then '_qname' else '_word')
};
(: Generate the same immutable table implementation with the chosen key comparison. :)
declare function m:specialize($n,$key) {
 if ($n/self::call[@name='string_eq']) then ir:eq($key,$n/*[1],$n/*[2])
 else element {name($n)} {
   for $a in $n/@* return if (name($a)='name' and ($n/self::function or $n/self::call) and
       $a=('table_find','table_get','table_put','table_remove','contains_string')) then attribute name {m:symbol(string($a),$key)} else $a,
   $n/* ! m:specialize(.,$key)
 }
};
declare function m:library() {
 let $base:=doc('maps.xml')/library/function
 return ($base,for $key in ('u32','#qname') return
     ($base[@name!='table_keys'],doc('../portable/stdlib.xml')/library/function[@name='contains_string']) ! m:specialize(.,$key))
};

(: A table is a vector of pointers to immutable (string key, value) pairs.
 : map:put copies only its pointer vector. The input table stays valid. :)
declare function m:operation($n,$fn,$args) {
 let $t:=$args[1]?type,$item:=m:item($t),$keytype:=m:key($t),$values:=$args?value,$types:=$args?type,
     $steps:=$args?steps,$key:=deep-equal(tail($types),$keytype)
 return if ($fn='map:size' and count($args)=1) then ir:bind($n,'u32',$steps,ir:read($values[1],0))
 else if ($fn=('map:contains','map:get','map:remove') and count($args)=2 and
    s:item($types[2])=('string','#qname','u32','bool') and s:item($types[2]) ne $keytype and
    ($fn='map:remove' or not(starts-with($types[2],'seq:')))) then
    if ($fn='map:contains') then ir:val('bool',$steps,ir:lit(0))
    else if ($fn='map:remove') then ir:val($t,$steps,$values[1])
    else ir:val('seq:#empty',$steps,<string value=""/>)
 else if ($fn='map:keys' and count($args)=1) then ir:bind($n,'seq:'||$keytype,$steps,ir:call('table_keys',$values))
 else if ($fn='map:put' and count($args)=3 and ($types[2]=$keytype or $item='#empty')) then
   let $target:=if ($item='#empty') then $types[3] else $item,
       $v:=s:as($n,$args[3],$target)
   return ir:bind($n,m:type($types[2],$target),($args[1]?steps,$args[2]?steps,$v?steps),
      ir:call(m:symbol('table_put',$types[2]),($values[1],$values[2],$v?value,ir:lit(0))))
 else if ($fn='map:remove' and count($args)=2 and $types[2]=($keytype,'seq:'||$keytype,'seq:#empty')) then
   let $keys:=s:as($n,$args[2],'seq:'||$keytype)
   return ir:bind($n,$t,($args[1]?steps,$keys?steps),ir:call(m:symbol('table_remove',$keytype),($values[1],$keys?value)))
 else if ($fn='map:contains' and $key) then ir:bind($n,'bool',$steps,<ne>{ir:call(m:symbol('table_find',$keytype),$values),ir:lit(0)}</ne>)
 else if ($fn='map:get' and $key) then ir:bind($n,if (starts-with($item,'seq:')) then $item else 'seq:'||$item,
   $steps,ir:call(m:symbol('table_get',$keytype),($values,ir:lit(xs:integer(starts-with($item,'seq:'))))))
 else error((),'Unsupported '||$fn||' for '||string-join($types,', '))
};

declare function m:values($n,$table,$interface) {
 let $item:=m:item($table?type)
 return if ($item='#empty') then ir:val('seq:#empty',$table?steps,$table?value)
 else s:iterate($n,'map',ir:val('seq:#pair',$table?steps,$table?value),function($pair,$pos,$size) {
   ir:val($item,(),ir:read($pair?value,1))
 },$interface)
};
