module namespace m="urn:sxml:compiler:maps";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";
import module namespace cal="urn:sxml:compiler:calendar" at "calendar.xqm";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";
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

(: Preserve closed scalar entries for consumers that can specialize an option
 : map. The normal constructor still runs and checks duplicate keys. :)
declare function m:with-literals($table,$keys,$values) {
 if ((every $key in $keys satisfies $key?type='string' and exists($key?value/self::string)) and
     (every $v in $values satisfies ($v?type='string' and exists($v?value/self::string)) or
        ($v?type=('bool','u32') and exists($v?value/self::literal)) or $v?type='seq:#empty')) then
    map:put($table,'literal-map',map:merge(for $k at $i in $keys let $v:=$values[$i]
      return map:entry(string($k?value/@value),switch($v?type)
        case 'string' return string($v?value/@value) case 'bool' return xs:boolean($v?value/@value)
        case 'u32' return xs:integer($v?value/@value) default return ())))
 else $table
};
declare function m:is-table($t) { starts-with($t,'map:') or starts-with($t,'kmap:') };
declare function m:item($t) { if (starts-with($t,'kmap:')) then ir:member(ir:member($t)) else ir:member($t) };
declare function m:key($t) { if (starts-with($t,'kmap:')) then substring-before(ir:member($t),':') else 'string' };
declare variable $m:text-keys:=('string','#ncname','#uri','#untyped');
declare variable $m:numeric-keys:=($fp:numbers,$v:exact);
declare function m:shared-keys($a,$b) {
 v:is($a) or v:is($b) or ($a=$m:numeric-keys and $b=$m:numeric-keys) or
 ($a=$m:text-keys and $b=$m:text-keys) or ($a=$v:binary and $b=$v:binary) or ($a=$cal:types and $b=$cal:types and cal:matches($a,$b))
};
declare function m:type($key,$value) {
 if ($key='string') then 'map:'||$value else if ($key=($m:numeric-keys,$v:binary,'bool','#qname',$m:text-keys,$cal:types) or (v:is($key) and not(v:members($key)='#node'))) then 'kmap:'||$key||':'||$value
 else error((),'Unsupported map key layout '||$key)
};
declare function m:symbol($name,$key) {
 $name||(if ($key=($m:text-keys,$v:exact,$v:binary)) then '' else if (v:is($key)) then '_'||v:key-family($key)||'ged'
          else if ($key=$cal:types) then '_calendar' else if ($key=('f32','f64')) then '_'||$key else if ($key='#qname') then '_qname' else '_word')
};
(: Generate the same immutable table implementation with the chosen key comparison. :)
declare function m:specialize($n,$key) {
 if ($n/self::call[@name='string_eq']) then
    if (v:is($key)) then ir:call(v:key-helper('equal',$key),($n/*,ir:lit(0)))
    else if ($key=('f32','f64')) then fp:same-key(ir:val($key,(),$n/*[1]),ir:val($key,(),$n/*[2]))
    else if ($key=$cal:types) then <eq><compare-words>{$n/*,ir:lit(4)}</compare-words>{ir:lit(1)}</eq>
    else ir:eq($key,$n/*[1],$n/*[2])
 else element {name($n)} {
   for $a in $n/@* return if (name($a)='name' and ($n/self::function or $n/self::call) and
       $a=('table_find','table_get','table_put','table_remove','contains_string')) then attribute name {m:symbol(string($a),$key)} else $a,
   $n/* ! m:specialize(.,$key)
 }
};
declare function m:library() {
 let $base:=doc('maps.xml')/library/function
 return ($base,for $key in ('u32','#qname','#utc-date','f32','f64',v:join(('string','bool')),v:join(('f64','bool')),v:join(('#decimal','bool'))) return
     ($base[@name!='table_keys'],doc('../portable/stdlib.xml')/library/function[@name='contains_string']) ! m:specialize(.,$key))
};

declare function m:common($types) {
 let $typed:=$types[m:item(.)!='#empty'],
     $keys:=distinct-values($typed ! m:key(.)),
     $key:=if (empty($keys)) then 'string' else if (count($keys)=1) then $keys else exactly-one(v:join($keys)),
     $value:=if (empty($typed)) then '#empty' else s:common($typed ! ir:val(m:item(.),(),()))
 return m:type($key,$value)
};

declare function m:as($n,$value,$type,$interface) {
 if ($value?type='seq:#empty' or s:item($value?type)=$type) then $value
 else if (starts-with($value?type,'seq:')) then s:iterate($n,'map',$value,function($map,$p,$size){
   m:widen($map,m:key($type),m:item($type))},$interface)
 else m:widen($value,m:key($type),m:item($type))
};

(: Widen an already-realized table when an update introduces a key or value
 : layout that existing entries did not need. Redefining an immutable map
 : never changes the representation of the caller's earlier map. :)
declare function m:widen($table,$key,$value) {
 let $before:=$table?type,$oldkey:=m:key($before),$oldvalue:=m:item($before),$type:=m:type($key,$value)
 return if ($oldvalue='#empty' or (($oldkey=$key or (v:is($oldkey) and v:is($key))) and $value=$oldvalue)) then map:put($table,'type',$type)
 else let $stage:=document{<widen><pair><key/><value/></pair></widen>}/*,
          $pairs:=s:iterate($stage,'map',ir:val('seq:#pair',$table?steps,$table?value),function($p,$pos,$size){
            let $k:=s:as($stage/pair/key,ir:val($oldkey,(),ir:read($p?value,0)),$key),
                $v:=s:as($stage/pair/value,ir:val($oldvalue,(),ir:read($p?value,1)),$value)
            return ir:record($stage/pair,'#pair',($k,$v),false())
          },())
      return map:put($pairs,'type',$type)
};
(: A table is a vector of pointers to immutable (key, value) pairs.
 : map:put copies only its pointer vector. The input table stays valid. :)
declare function m:operation($n,$fn,$args) {
 let $t:=$args[1]?type,$item:=m:item($t),$keytype:=m:key($t),$values:=$args?value,$types:=$args?type,
     $steps:=$args?steps,$key:=deep-equal(tail($types),$keytype)
 return if ($fn='map:size' and count($args)=1) then ir:bind($n,'u32',$steps,ir:read($values[1],0))
 else if ($fn=('map:get','map:contains','map:remove','#position') and count($args)=2 and $keytype=$m:text-keys and
          s:item($types[2])=$m:text-keys and s:item($types[2]) ne $keytype) then
    let $shape:=(if (starts-with($types[2],'seq:')) then 'seq:' else '')||$keytype
    return m:operation($n,$fn,($args[1],map:put($args[2],'type',$shape)))
 else if ($fn=('map:get','map:contains','map:remove','#position') and count($args)=2 and
      m:shared-keys($keytype,s:item($types[2])) and $keytype ne s:item($types[2]) and
      exists(v:join(($keytype,s:item($types[2]))))) then
    let $union:=v:join(($keytype,s:item($types[2]))),$table:=m:widen($args[1],$union,$item),
        $key:=s:as(document{<key/>}/*,$args[2],(if ($fn='map:remove') then 'seq:' else '')||$union)
    return m:operation($n,$fn,($table,$key))
 else if ($fn=('map:contains','map:get','map:remove','#position') and count($args)=2 and
    s:item($types[2])=($m:text-keys,'#qname',$v:binary,$m:numeric-keys,$cal:types,'bool') and s:item($types[2]) ne $keytype and
    ($fn='map:remove' or not(starts-with($types[2],'seq:')))) then
    if ($fn='#position') then ir:val('u32',$steps,ir:lit(0))
    else if ($fn='map:contains') then ir:val('bool',$steps,ir:lit(0))
    else if ($fn='map:remove') then ir:val($t,$steps,$values[1])
    else ir:val('seq:#empty',$steps,<string value=""/>)
 else if ($fn='map:keys' and count($args)=1) then ir:bind($n,'seq:'||$keytype,$steps,ir:call('table_keys',$values))
 else if ($fn='map:put' and count($args)=3) then
   let $target-key:=if ($item='#empty') then $types[2] else if ($types[2]=$keytype) then $keytype
                    else exactly-one(v:join(($keytype,$types[2]))),
       $target:=if ($item='#empty') then $types[3] else s:common((ir:val($item,(),()),$args[3])),
       $table:=m:widen($args[1],$target-key,$target),$key:=s:as(document{<key/>}/*,$args[2],$target-key),
       $v:=s:as(document{<value/>}/*,$args[3],$target)
   return ir:bind($n,$table?type,($table?steps,$key?steps,$v?steps),
      ir:call(m:symbol('table_put',$target-key),($table?value,$key?value,$v?value,ir:lit(0))))
 else if ($fn='map:remove' and count($args)=2 and $types[2]=($keytype,'seq:'||$keytype,'seq:#empty')) then
   let $keys:=s:as($n,$args[2],'seq:'||$keytype)
   return ir:bind($n,$t,($args[1]?steps,$keys?steps),ir:call(m:symbol('table_remove',$keytype),($values[1],$keys?value)))
 else if ($fn='#position' and $key) then ir:bind($n,'u32',$steps,ir:call(m:symbol('table_find',$keytype),$values))
 else if ($fn='map:contains' and $key) then ir:bind($n,'bool',$steps,<ne>{ir:call(m:symbol('table_find',$keytype),$values),ir:lit(0)}</ne>)
 else if ($fn='map:get' and $key) then ir:bind($n,if (starts-with($item,'seq:')) then $item else 'seq:'||$item,
   $steps,ir:call(m:symbol('table_get',$keytype),($values,ir:lit(xs:integer(starts-with($item,'seq:'))))))
 else error((),'Unsupported '||$fn||' for '||string-join($types,', '))
};

declare function m:default($n,$table,$key,$fallback) {
 let $item:=m:item($table?type),
     $pos:=m:operation(document{<lookup/>}/*,'#position',(ir:use($table),ir:use($key))),
     $present:=if ($item='#empty') then ir:lit(0)
       else if (map:contains($table,'literal-map') and $key?value/self::string and $key?type=$m:text-keys) then
           ir:lit(xs:integer(map:contains($table?literal-map,string($key?value/@value))))
       else $pos?value,
     $row:=<index>{$table?value,$pos?value}</index>,
     $pick:=s:choice($n,$present,ir:val($item,(),ir:read($row,1)),ir:use($fallback))
 return map:put($pick,'steps',($table?steps,$key?steps,$fallback?steps,$pos?steps,$pick?steps))
};

declare function m:values($n,$table,$interface) {
 let $item:=m:item($table?type)
 return if ($item='#empty') then ir:val('seq:#empty',$table?steps,$table?value)
 else s:iterate($n,'map',ir:val('seq:#pair',$table?steps,$table?value),function($pair,$pos,$size) {
   ir:val($item,(),ir:read($pair?value,1))
 },$interface)
};
