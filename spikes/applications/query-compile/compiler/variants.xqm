module namespace v="urn:sxml:compiler:variants";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

(: The tags are powers of two so that sequence type tests can use a single mask.
 : A cell is immutable. Widening its static set of alternatives costs no words. :)
declare variable $v:tags:=map{'bool':1,'u32':2,'string':4,'#node':8,'#untyped':16,
    '#utc-dateTimeStamp':32,'#utc-dateTime':64,'#utc-date':128,'#utc-time':256,'#uri':512,'#ncname':1024,
    'f32':2048,'f64':4096,'#qname':8192,'#integer':16384,'#decimal':32768,'#hexBinary':65536,'#base64Binary':131072};
declare function v:is($t) {starts-with($t,'#union/')} ;
declare function v:members($t) {if (v:is($t)) then tokenize(substring-after($t,'/'),'\+') else $t};
declare variable $v:binary:=('#hexBinary','#base64Binary');
declare variable $v:exact:=('#integer','#decimal');
declare function v:with-floats($type) {v:members($type)=('f32','f64')};
declare function v:key-family($type) {
 if (v:members($type)=$v:exact) then 'exact_tag' else if (v:with-floats($type)) then 'numeric_tag' else 'tag'
};
declare function v:key-helper($name,$type) {
 v:key-family($type)||'_'||$name
};
declare function v:join($types) {
 let $members:=sort(distinct-values($types ! v:members(.) ! (if (.='#document') then '#node' else .)))
 return if (exists($members) and (every $t in $members satisfies map:contains($v:tags,$t)))
        then (if (count($members)=1) then $members else '#union/'||string-join($members,'+')) else ()
};
declare function v:tag($ref) {ir:read($ref,0)};
declare function v:payload($item,$type) {ir:val($type,(),ir:read($item?value,1))};
declare function v:matches($ref,$members) {
 let $mask:=sum($members ! $v:tags(.))
 return if ($mask=0) then ir:lit(0)
      else <mod><div>{ir:lit($mask),v:tag($ref)}</div>{ir:lit(2)}</mod>
};
declare function v:convert($n,$item,$type) {
 let $from:=$item?type,$to:=v:members($type)
 return if ($from=$type or $from='#error') then map:put($item,'type',$type)
 else if (v:is($from)) then
    let $all:=every $t in v:members($from) satisfies $t=$to,
        $checked:=if ($all) then () else <if><not>{v:matches($item?value,$to)}</not>
          <let name="{ir:local($n,'tagError')}"><fail>{ir:lit(100)}</fail></let></if>
    return ir:val($type,($item?steps,$checked),if (v:is($type)) then $item?value else v:payload($item,$type)?value)
 else if ($from='#document' and $to='#node') then v:convert($n,map:put($item,'type','#node'),$type)
 else if (v:is($type) and $from=$to) then
    ir:record($n,$type,(ir:val('u32',(),ir:lit($v:tags($from))),$item),false())
 else ir:require($item,$type)
};
(: Specialize each possible scalar case. Only the matching branch runs. :)
declare function v:dispatch($name,$item,$result,$action) {
 let $branches:=for $type in v:members($item?type) let $value:=$action(v:payload($item,$type))
     return <if><eq>{v:tag($item?value),ir:lit($v:tags($type))}</eq>
               {$value?steps}<set name="{$name}">{$value?value}</set></if>
 return ir:val($result,($item?steps,<let name="{$name}">{ir:lit(0)}</let>,$branches),ir:reg($name))
};
