module namespace ct="urn:sxml:compiler:collection-types";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";
import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
import module namespace layout="urn:sxml:compiler:layout" at "layout.xqm";

declare function ct:every($n,$source,$action,$interface) {
 if (starts-with($source?type,'seq:')) then s:iterate($n,'every',$source,function($one,$pos,$size){$action($one)},$interface)
 else $action($source)
};
declare function ct:and($values) {
 ir:val('bool',$values?steps,fold-left($values?value,ir:lit(1),function($all,$part){<and>{$all,$part}</and>}))
};

declare function ct:one($n,$value,$test,$interface) {
 let $shape:=$value?type,$kind:=string($test/@item),$record:=$interface/record[@name=$shape and not(@element)],
     $p:=$value?value
 return if ($kind='choice') then
   let $parts:=for $branch in $test/member/test return ct:matches(document{<alternative/>}/*,$value,$branch,$interface)
   return ir:val('bool',$parts?steps,fold-left($parts?value,ir:lit(0),function($some,$next){<or>{$some,$next}</or>}))
 else if ($kind='array' and starts-with($shape,'array:')) then
   ct:every($n,ir:val('seq:'||ir:member($shape),(),$p),function($v){
     ct:matches(document{<member/>}/*,$v,$test/member/test,$interface)},$interface)
 else if ($kind='map' and m:is-table($shape)) then
   if (m:item($shape)='#empty') then ir:val('bool',(),ir:lit(1))
   else ct:every($n,ir:val('seq:#pair',(),$p),function($pair){
      ct:and((ct:matches(document{<key/>}/*,ir:val(m:key($shape),(),ir:read($pair?value,0)),$test/key/test,$interface),
              ct:matches(document{<value/>}/*,ir:val(m:item($shape),(),ir:read($pair?value,1)),$test/value/test,$interface)))
   },$interface)
 else if ($kind='map' and $record) then ct:and(for $field at $i in $record/field return
    (ct:matches(document{<key/>}/*,ir:val('string',(),<string value="{$field/@name}"/>),$test/key/test,$interface),
     ct:matches(document{<value/>}/*,ir:val(string($field/@type),(),ir:read($p,$i - 1)),$test/value/test,$interface)))
 else if ($shape='#opaque-map' and $kind='map') then error((),'Structural map test requires entry layouts')
 else ir:val('bool',(),ir:lit(0))
};

(: If the inferred layout already implies a nested type, elide the walk.
 : Cardinalities and name tests that depend on the input still run. :)
declare function ct:implies($shape,$test,$interface) {
 let $kind:=string($test/@item),$occ:=string($test/@occurrence)
 return if ($test/(@uri|@name) or $kind='choice') then false()
 else if ($test/*) then layout:collection($shape,$kind,$occ,$interface,function($member,$role){
     ct:implies($member,$test/*[local-name()=$role]/test,$interface)})
 else layout:fits($shape,$kind,$occ,$interface)
};

declare function ct:matches($n,$value,$test,$interface) {
 let $kind:=string($test/@item),$occ:=string($test/@occurrence)
 return if (ct:implies($value?type,$test,$interface)) then ir:val('bool',(),ir:lit(1))
 else if (empty($test/*)) then ir:val('bool',(),s:type-test($value,$kind,$occ,$interface,$test))
 else let $card:=s:type-test($value,'item',$occ,$interface),
          $all:=ct:every($n,$value,function($v){ct:one(document{<item/>}/*,$v,$test,$interface)},$interface)
      return ir:val('bool',$all?steps,<and>{$card,$all?value}</and>)
};
