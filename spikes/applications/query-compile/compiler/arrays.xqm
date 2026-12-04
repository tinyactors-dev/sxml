module namespace arr="urn:sxml:compiler:arrays";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";

(: Positions at the XDM boundary are one-based. Guard before subtracting,
 : including for subarray(size + 1, 0), which is a valid empty slice. :)
declare function arr:access($n,$op,$args) {
 let $array:=$args[1],$p:=$array?value,$size:=ir:read($p,0),
     $i:=ir:require($args[2],'u32')?value,$offset:=<sub>{$i,ir:lit(1)}</sub>,
     $left:=<sub>{$size,$offset}</sub>,
     $length:=if ($op='subarray' and count($args)=3) then ir:require($args[3],'u32')?value else $left,
     $bad:=if ($op='subarray') then <not><and><le>{$offset,$size}</le><le>{$length,$left}</le></and></not>
           else <gt>{$i,$size}</gt>,
     $steps:=($args?steps,<if><not><and>{$i}<not>{$bad}</not></and></not>
       <let name="{ir:local($n,'bounds')}"><fail>{ir:lit(103)}</fail></let></if>),
     $item:=ir:member($array?type)
 return if ($op='get') then ir:bind($n,if ($item='#empty') then '#error' else $item,$steps,<index>{$p,$i}</index>)
 else if ($op='put') then ir:bind($n,$array?type,$steps,ir:call('array_put',($p,$i,$args[3]?value)))
 else ir:bind($n,$array?type,$steps,ir:call('slice',($p,$offset,$length)))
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
