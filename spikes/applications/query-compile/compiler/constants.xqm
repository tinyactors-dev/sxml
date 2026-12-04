module namespace p="urn:sxml:compiler:constants";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";
declare function p:pack($type as xs:string,$v,$i as element(interface),$at as xs:integer) as map(*) {
  if ($type='u32' and $v instance of xs:numeric and $v ge 0 and $v le 4294967295 and floor($v) eq $v) then map{'ref':xs:integer($v),'words':()}
  else if ($type='bool' and $v instance of xs:boolean) then map{'ref':xs:integer($v),'words':()}
  else if ($type='f32' and $v instance of xs:float) then map{'ref':fp:words('f32',$v),'words':()}
  else if ($type='f64' and $v instance of xs:double) then map{'ref':$at,'words':fp:words('f64',$v)}
  else if ($type='string' and $v instance of xs:string) then map{'ref':$at,'words':(string-length($v),string-to-codepoints($v))}
  else let $list:=starts-with($type,'array:') or starts-with($type,'seq:'),
           $fields:=$i/record[@name=$type]/field,
           $items:=if ($list) then (if ($v instance of array(*)) then $v?* else $v) else (),
           $size:=if ($list) then count($items) else count($fields),
           $base:=$at+$size+xs:integer($list)
       return if (not($list) and (empty($fields) or not($v instance of map(*)))) then error((),'Invalid static value for '||$type)
       else let $state:=fold-left(1 to $size,map{'head':(), 'tail':(), 'at':$base},function($s,$j){
                  let $part:=if ($list) then p:pack(substring-after($type,':'),$items[$j],$i,$s?at)
                             else p:pack(string($fields[$j]/@type),$v(string($fields[$j]/@name)),$i,$s?at)
                  return map{'head':($s?head,$part?ref),'tail':($s?tail,$part?words),'at':$s?at+count($part?words)}
                })
            return map{'ref':$at,'words':(if ($list) then $size else (),$state?head,$state?tail)}
};
