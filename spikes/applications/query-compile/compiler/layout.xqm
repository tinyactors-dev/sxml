module namespace layout="urn:sxml:compiler:layout";

(: Does every value of this boundary layout satisfy a checked XDM sequence type? :)
declare function layout:fits($layout,$item,$occ,$interface) {
 let $vector:=starts-with($layout,'seq:'),
     $member:=if ($vector) then substring-after($layout,':') else $layout,
     $kind:=if ($member='u32') then 'integer' else if ($member='bool') then 'boolean'
            else if ($member='#function') then 'function' else if ($member='f32') then 'float' else if ($member='f64') then 'double'
            else if ($member='string') then 'string' else if (starts-with($member,'array:')) then 'array'
            else if (starts-with($member,'map:')) then 'map'
            else if ($interface/record[@name=$member]/@element) then 'element'
            else if ($interface/record[@name=$member]) then 'map' else ''
 return if ($layout='seq:#empty') then $occ=('1','3','5','7') else
   (if ($vector) then $occ='7' else $occ=('2','3','6','7')) and $kind ne '' and
   ($item=($kind,'item') or ($item='atomic' and $kind=('integer','float','double','string','boolean')) or
    ($item='numeric' and $kind=('integer','float','double')))
};

declare function layout:declared($type,$shape,$interface) {
 let $s:=$type/sequence_type,$n:=$s/*,$record:=$interface/record[@name=$shape]
 return count($n)=1 and (
   if ($n/self::element_node_type) then $s/@detail='2' and $record/@element=$n/name_test_union/ncname
   else let $k:=string($n),$item:=if ($k='array(*)') then 'array' else if ($k='map(*)') then 'map'
      else if ($k='item()') then 'item' else if (starts-with($k,'xs:')) then substring-after($k,':') else ''
   return layout:fits($shape,$item,string($s/@detail),$interface))
};
