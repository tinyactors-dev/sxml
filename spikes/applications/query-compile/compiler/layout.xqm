module namespace layout="urn:sxml:compiler:layout";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";

(: Does every value of this boundary layout satisfy a checked XDM sequence type? :)
declare function layout:fits($layout,$item,$occ,$interface) {
 let $vector:=starts-with($layout,'seq:'),
     $member:=if ($vector) then substring-after($layout,':') else $layout,
     $kind:=if ($member=('u32','#integer')) then 'integer' else if ($member='bool') then 'boolean'
            else if (starts-with($member,'#utc-')) then substring-after($member,'#utc-')
            else if ($member=$v:binary) then substring($member,2) else if ($member='#decimal') then 'decimal' else if ($member='#untyped') then 'untypedAtomic' else if ($member='#ncname') then 'NCName' else if ($member='#uri') then 'anyURI' else if ($member='#qname') then 'qname' else if ($member='#atomized-node') then 'atomic' else if ($member='#document') then 'document' else if ($member='#node') then 'node'
            else if ($member='#function') then 'function' else if ($member='f32') then 'float' else if ($member='f64') then 'double'
            else if ($member='string') then 'string' else if (starts-with($member,'array:')) then 'array'
            else if ((starts-with($member,'map:') or starts-with($member,'kmap:') or $member='#opaque-map')) then 'map'
            else if ($interface/record[@name=$member]/@element) then 'element'
            else if ($interface/record[@name=$member]) then 'map' else ''
 return if (v:is($member)) then every $t in v:members($member) satisfies
             layout:fits(if ($vector) then 'seq:'||$t else $t,$item,$occ,$interface)
        else if ($layout='seq:#empty') then $occ=('1','3','5','7') else
   (if ($vector) then $occ='7' else $occ=('2','3','6','7')) and $kind ne '' and
   ($item=($kind,'item') or ($kind='dateTimeStamp' and $item='dateTime') or ($kind='NCName' and $item=('Name','token','normalizedString','string')) or ($item='any' and $kind=('document','node','element')) or ($item='atomic' and $kind=('integer','decimal','float','double','string','boolean','qname','anyURI','NCName','untypedAtomic','hexBinary','base64Binary','date','time','dateTime','dateTimeStamp')) or
    ($item='numeric' and $kind=('integer','decimal','float','double')) or ($item='decimal' and $kind='integer') or
    ($item='function' and $kind=('map','array')) or ($item='node' and $kind=('element','document')))
};

declare function layout:collection($shape,$kind,$occ,$interface,$test) {
 let $member:=if (starts-with($shape,'seq:')) then substring-after($shape,'seq:') else $shape,
     $record:=$interface/record[@name=$member and not(@element)]
 return layout:fits($shape,$kind,$occ,$interface) and
   (if ($shape='seq:#empty') then true()
    else if ($kind='array') then starts-with($member,'array:') and
      ($member='array:#empty' or $test(substring-after($member,'array:'),'member'))
    else if (starts-with($member,'map:')) then $member='map:#empty' or
      ($test('string','key') and $test(substring-after($member,'map:'),'value'))
    else if (starts-with($member,'kmap:')) then
      let $rest:=substring-after($member,'kmap:') return
        $test(substring-before($rest,':'),'key') and $test(substring-after($rest,':'),'value')
    else exists($record) and (empty($record/field) or
      ($test('string','key') and (every $field in $record/field satisfies $test(string($field/@type),'value')))))
};
declare function layout:checked($shape,$item,$occ,$unit,$interface) {
 let $type:=$unit/*[@id=$item][self::member-type or self::entry-type]
 return if (empty($type)) then layout:fits($shape,$item,$occ,$interface)
 else layout:collection($shape,if ($type/self::member-type) then 'array' else 'map',$occ,$interface,
   function($nested,$role){
     let $field:=$type/*[local-name()=$role]
     return layout:checked($nested,string($field/@type),string(($field/@occurrence,'2')[1]),$unit,$interface)
   })
};
declare function layout:declared($type,$shape,$interface) {
 layout:syntax($type/sequence_type,$shape,$interface)
};
declare function layout:syntax($s,$shape,$interface) {
 let $n:=$s/*,$record:=$interface/record[@name=$shape]
 return count($n)=1 and (
   if ($n/self::element_node_type) then $s/@detail='2' and $record/@element=$n/name_test_union/ncname
   else if ($n/self::typed_array_type or $n/self::typed_map_type) then
     layout:collection($shape,if ($n/self::typed_array_type) then 'array' else 'map',string($s/@detail),$interface,
       function($nested,$role){let $field:=$n/*[@field=$role]
         return layout:syntax(if ($role='key') then <sequence_type detail="2">{$field}</sequence_type> else $field,$nested,$interface)})
   else let $k:=string($n),$item:=if ($k='array(*)') then 'array' else if ($k='map(*)') then 'map'
      else if ($k='item()') then 'item' else if ($k='xs:QName') then 'qname' else if (starts-with($k,'xs:')) then substring-after($k,':') else ''
   return layout:fits($shape,$item,string($s/@detail),$interface))
};

declare function layout:lexical-item($s,$ns) {
 let $n:=$s/*[1],$name:=string($n),
     $kinds:=map{'item()':'item','array(*)':'array','map(*)':'map','function(*)':'function','node()':'node','element()':'element'},
     $schema:='http://www.w3.org/2001/XMLSchema'
 return if ($s/@detail='1') then 'item'
 else if (map:contains($kinds,$name)) then $kinds($name)
 else if ((starts-with($name,'xs:') and not(map:contains($ns,'xs'))) or
          $ns(substring-before($name,':'))=$schema) then
    let $local:=substring-after($name,':') return if ($local='anyAtomicType') then 'atomic' else if ($local='QName') then 'qname' else $local
 else if (starts-with($name,'Q{'||$schema||'}')) then
    let $local:=substring-after($name,'}') return if ($local='QName') then 'qname' else if ($local='anyAtomicType') then 'atomic' else $local
 else error((),'Unsupported sequence type '||$name)
};

declare function layout:node-name($lex,$kind,$ns) {
 let $t:=string($lex),$p:=if ($lex/self::prefixed_name) then substring-before($t,':') else '',
     $name:=if ($lex/self::ncname) then $t else if ($p!='') then substring-after($t,':')
            else if ($lex/self::uri_qualified_name) then substring-after($t,'}') else error((),'Expected a static node name'),
     $uri:=if ($lex/self::uri_qualified_name) then substring-before(substring($t,3),'}')
           else if ($p!='' and not(map:contains($ns,$p))) then error((),'Unbound node name prefix '||$p)
           else if ($p!='' or $kind='element') then string($ns($p)) else ''
 return <expanded_qname name="{$name}" uri="{$uri}" prefix="{$p}"/>
};

(: Resolve native type IDs while the checked unit is in scope. The resulting
 : tree contains only XDM item tests and occurrence indicators. :)
declare function layout:checked-test($ref,$unit) {
 let $def:=$unit/*[@id=$ref/@type][self::entry-type or self::member-type or self::choice],
     $kind:=if ($def/self::entry-type) then 'map' else if ($def/self::member-type) then 'array'
            else if ($def/self::choice) then 'choice' else string($ref/@type)
 return <test item="{$kind}" occurrence="{($ref/@occurrence,'2')[1]}">{$ref/(@uri|@name),
   for $field in $def/* return element {local-name($field)} {layout:checked-test($field,$unit)}}</test>
};

declare function layout:syntax-test($s,$ns) {
 let $n:=$s/*[1],$fields:=$n/*,$kind:=if ($n/self::typed_map_type) then 'map' else if ($n/self::typed_array_type) then 'array'
     else if (($n/self::element_node_type or $n/self::attribute_node_type) and count($n/*)=count($n/name_test_union))
          then substring-before(name($n),'_node_type')
     else if ($n/self::document_node_type and empty($n/*)) then 'document' else layout:lexical-item($s,$ns),
     $name:=$n/name_test_union/*[not(self::wildcard[.='*'])]
 return <test item="{$kind}" occurrence="{$s/@detail}">{
    if ($name) then layout:node-name(exactly-one($name),$kind,$ns)/(@name|@uri) else (),
    if ($n/self::typed_map_type or $n/self::typed_array_type) then for $f in $fields return
      element {string($f/@field)} {layout:syntax-test(if ($f/@field='key') then <sequence_type detail="2">{$f}</sequence_type> else $f,$ns)} else ()
 }</test>
};
