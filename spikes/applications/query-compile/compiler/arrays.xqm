module namespace arr="urn:sxml:compiler:arrays";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";

declare function arr:index($value,$negative) {
 if ($value?type='u32') then $value?value else
   ir:call('array_index',($value?value,ir:lit($negative)))
};

(: Validate start before subtracting one, then validate the optional length.
 : A missing length means the entire suffix, including an empty suffix. :)
declare function arr:access($n,$op,$args) {
 let $array:=$args[1],$p:=$array?value,$size:=ir:read($p,0),$one:=ir:lit(1),
     $idx:=ir:local($n,'subscript'),$i:=ir:reg($idx),$offset:=<sub>{$i,$one}</sub>,
     $left:=<sub>{$size,$offset}</sub>,$end:=$op=('subarray','insert-before'),
     $invalid:=if ($end) then <gt>{$offset,$size}</gt> else <gt>{$i,$size}</gt>,
     $fail:=<let name="{ir:local($n,'bounds')}"><fail>{ir:lit(103)}</fail></let>,
     $steps:=($args?steps,<let name="{$idx}">{arr:index($args[2],103)}</let>,
        <if><not><and>{$i}<not>{$invalid}</not></and></not>{$fail}</if>),
     $item:=ir:member($array?type)
 return if ($op='get') then ir:bind($n,if ($item='#empty') then '#error' else $item,$steps,<index>{$p,$i}</index>)
 else if ($op=('put','insert-before')) then
   ir:bind($n,$array?type,$steps,ir:call(if ($op='put') then 'array_put' else 'array_insert',($p,$i,$args[3]?value)))
 else let $arg:=$args[3],$len:=ir:local($n,'length'),$length:=ir:reg($len),
          $set:=if (empty($arg) or $arg?type='seq:#empty') then ()
                else <set name="{$len}">{arr:index(s:at($arg,$one),128)}</set>
      return ir:bind($n,$array?type,($steps,<let name="{$len}">{$left}</let>,
        if ($set and starts-with($arg?type,'seq:')) then <if>{s:size($arg),$set}</if> else $set,
        <if><gt>{$length,$left}</gt>{$fail}</if>),ir:call('slice',($p,$offset,$length)))
};

declare function arr:default($n,$array,$index,$fallback) {
 let $member:=ir:member($array?type),$known:=($index?value/self::literal/@value,$index?value/self::string/@value) ! xs:integer(.),
     $slot:=ir:local($n,'index'),$i:=ir:reg($slot),
     $found:=if ($member='#empty' or (exists($known) and ($known lt 1 or $known gt 4294967295))) then ir:lit(0)
       else if (exists($known) and map:contains($array,'member-count')) then ir:lit(xs:integer($known le $array?member-count))
       else <and>{$i}<le>{$i,ir:read($array?value,0)}</le></and>,
     $pick:=s:choice($n,$found,ir:val($member,(),<index>{$array?value,$i}</index>),ir:use($fallback))
 return map:put($pick,'steps',($array?steps,$index?steps,$fallback?steps,
    <let name="{$slot}">{arr:index($index,0)}</let>,$pick?steps))
};

declare function arr:change($n,$op,$args,$interface) {
 let $source:=$args[1],$new:=$args[last()],$old:=ir:member($source?type),
     $member:=if ($old='#empty') then $new?type else s:common((ir:val($old,(),()),$new)),
     $array:=if ($member=$old or $old='#empty') then map:put(ir:use($source),'type','array:'||$member)
             else s:iterate(document{<widen/>}/*,'array-map',ir:val('seq:'||$old,(),$source?value),
               function($v,$p,$size){s:as(document{<member/>}/*,$v,$member)},$interface),
     $value:=s:as(document{<newMember/>}/*,ir:use($new),$member),
     $result:=if ($op='append') then ir:bind($n,$array?type,($array?steps,$value?steps),ir:call('append_one',($array?value,$value?value)))
              else arr:access($n,$op,($array,ir:use($args[2]),$value))
 return map:put($result,'steps',($args?steps,$result?steps))
};

declare function arr:remove($n,$array,$positions,$interface) {
 if ($positions?type='seq:#empty') then map:put($array,'steps',($array?steps,$positions?steps))
 else let $indexes:=if (s:item($positions?type)='u32') then s:as($n,$positions,'seq:u32') else
       s:iterate(document{<positions/>}/*,'map',$positions,function($i,$p,$size){
         ir:val('u32',(),arr:index($i,103))},$interface)
      return ir:bind($n,$array?type,($array?steps,$indexes?steps),ir:call('array_remove',($array?value,$indexes?value)))
};

declare function arr:items($n,$array,$interface) {
 let $item:=ir:member($array?type),$members:=ir:val('seq:'||$item,$array?steps,$array?value)
 return if (starts-with($item,'seq:')) then s:iterate($n,'map',$members,function($v,$p,$size){$v},$interface)
        else $members
};

declare function arr:split($n,$array,$interface) {
 let $member:=ir:member($array?type),$source:=map:put($array,'type','seq:'||$member)
 return s:iterate($n,'map',$source,function($item,$p,$size){
   ir:record(document{<member/>}/*,$array?type,$item,true())
 },$interface)
};

declare function arr:join($n,$source,$interface) {
 let $type:=s:item($source?type)
 return if ($source?type='seq:#empty') then map:put($source,'type','array:#empty')
 else if (starts-with($source?type,'array:')) then $source
 else if (starts-with($type,'array:')) then
   let $members:=s:iterate($n,'map',$source,function($array,$p,$size){
     map:put($array,'type','seq:'||ir:member($type))
   },$interface)
   return map:put($members,'type',$type)
 else if (starts-with($source?type,'seq:')) then
   ir:val('array:#empty',($source?steps,<if>{s:size($source)}<let name="{ir:local($n,'badArray')}"><fail>{ir:lit(100)}</fail></let></if>),<string value=""/>)
 else ir:bind($n,'#error',$source?steps,<fail>{ir:lit(100)}</fail>)
};

(: Each recursion removes a statically known array layer. At the leaves,
 : maps and nodes retain their identity, and member sequences concatenate. :)
declare function arr:flatten($n,$source,$interface) {
 if (starts-with($source?type,'array:')) then
   arr:flatten(document{<nested/>}/*,arr:items($n,$source,$interface),$interface)
 else if (starts-with(s:item($source?type),'array:')) then
   s:iterate($n,'map',$source,function($array,$p,$size){arr:flatten(document{<nested/>}/*,$array,$interface)},$interface)
 else $source
};
