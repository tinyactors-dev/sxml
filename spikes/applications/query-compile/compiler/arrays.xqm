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
