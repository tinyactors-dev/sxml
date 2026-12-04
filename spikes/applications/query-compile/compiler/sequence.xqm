module namespace s="urn:sxml:compiler:sequence";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";

declare function s:item($type) { if (starts-with($type,'seq:')) then ir:member($type) else $type };
declare function s:size($v) { if (starts-with($v?type,'seq:')) then ir:read($v?value,0) else ir:lit(1) };
declare function s:at($v,$i) {
 if (starts-with($v?type,'seq:')) then ir:val(s:item($v?type),(),<index>{$v?value,$i}</index>) else ir:use($v)
};
declare function s:push($n,$p,$v) {
 <let name="{ir:local($n,'push')}">{ir:call(if (starts-with($v?type,'seq:')) then 'push_all' else 'push',($p,$v?value))}</let>
};
declare function s:join-type($values) {
 let $types:=distinct-values($values?type ! s:item(.))[. ne '#empty']
 return if (empty($types)) then '#empty' else exactly-one($types)
};
declare function s:as($n,$v,$type) {
 if ($v?type=$type) then $v
 else if (starts-with($type,'seq:') and $v?type='seq:#empty') then ir:val($type,$v?steps,$v?value)
 else if ($type='seq:'||$v?type) then
   let $p:=ir:local($n,'singleton') return ir:val($type,($v?steps,
     <let name="{$p}"><alloc>{ir:lit(2)}</alloc></let>,<write>{ir:reg($p),ir:lit(1)}</write>,
     <write><add>{ir:reg($p),ir:lit(1)}</add>{$v?value}</write>),ir:reg($p))
 else ir:require($v,$type)
};

(: Predicate truth differs from effective boolean value for a single number. :)
declare function s:test-item($v,$position,$interface) {
 let $t:=$v?type,$word:=$v?value,$zero:=ir:val('u32',(),ir:lit(0))
 return if ($t='bool') then $word
 else if ($interface/record[@name=$t]/@element) then ir:lit(1)
 else if ($t='string') then <ne>{ir:read($word,0),ir:lit(0)}</ne>
 else if ($t='u32') then if ($position) then <eq>{$word,$position}</eq> else <ne>{$word,ir:lit(0)}</ne>
 else if ($t=('f32','f64')) then
   if ($position) then fp:binary('value_equal',$v,ir:val('u32',(),$position))?value
   else <and>{fp:binary('value_equal',$v,$v)?value,fp:binary('value_not_equal',$v,$zero)?value}</and>
 else <fail>{ir:lit(102)}</fail>
};
declare function s:test($n,$v,$position,$interface) {
 let $type:=s:item($v?type)
 return if ($v?type='seq:#empty') then ir:val('bool',$v?steps,ir:lit(0))
 else if (not(starts-with($v?type,'seq:'))) then ir:val('bool',$v?steps,s:test-item($v,$position,$interface))
 else if ($interface/record[@name=$type]/@element) then ir:val('bool',$v?steps,<ne>{s:size($v),ir:lit(0)}</ne>)
 else let $out:=ir:local($n,'truth'),$size:=s:size($v)
      return ir:val('bool',($v?steps,<let name="{$out}">{ir:lit(0)}</let>,
        <if>{$size}<if><eq>{$size,ir:lit(1)}</eq>
          <set name="{$out}">{s:test-item(s:at($v,ir:lit(1)),$position,$interface)}</set>
          <else><set name="{$out}"><fail>{ir:lit(102)}</fail></set></else></if></if>),ir:reg($out))
};

declare function s:iterate($n,$mode,$source,$callback,$interface) {
 s:loop($n,$mode,$source,$callback,$interface,s:size($source))
};
declare function s:loop($n,$mode,$source,$callback,$interface,$size) {
 let $quantified:=$mode=('some','every'),$index:=ir:local($n,'index'),$i:=ir:reg($index),
     $item:=s:at($source,$i),
     $out:=ir:local($n,'result'),$p:=ir:reg($out)
 return if ($source?type='seq:#empty') then
   if ($quantified) then ir:val('bool',$source?steps,ir:lit(xs:integer($mode='every'))) else $source
 else let $v:=$callback($item,ir:val('u32',(),$i),ir:val('u32',(),$size)),
          $test:=if ($mode='map') then () else s:test($n,$v,if ($mode='filter') then $i else (),$interface),
          $builder:=if ($quantified) then () else ir:record($n,'builder',for $j in 1 to 3 return ir:val('u32',(),ir:lit(0)),false()),
          $steps:=($source?steps,$builder?steps,
             if ($quantified) then <let name="{$out}">{ir:lit(xs:integer($mode='every'))}</let> else (),
             <let name="{$index}">{ir:lit(0)}</let>,
             <while><lt>{$i,$size}</lt><set name="{$index}"><add>{$i,ir:lit(1)}</add></set>{
               if ($mode='map') then ($v?steps,s:push($n,$builder?value,$v))
               else if ($mode='filter') then ($test?steps,<if>{$test?value,s:push($n,$builder?value,$item)}</if>)
               else ($test?steps,<if>{if ($mode='every') then <not>{$test?value}</not> else $test?value}
                  <set name="{$out}">{ir:lit(xs:integer($mode='some'))}</set><break/></if>)
             }</while>)
      return if ($quantified) then ir:val('bool',$steps,$p)
             else ir:bind($n,'seq:'||(if ($mode='filter') then $item?type else s:item($v?type)),$steps,ir:call('finish',$builder?value))
};
