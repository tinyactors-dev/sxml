module namespace vm="urn:codemode:evaluator";
import module namespace ctl="urn:sxml:machine:control" at "../../control.xqm";
declare variable $vm:moves := array{
  for $phase in ("new","running","waiting","done","failed"), $signal in ("start","effect","grant","deny","return")
  let $m:=ctl:step($phase,$signal)
  return map{"from":$phase,"signal":$signal,"phase":string($m/@phase),"action":string($m/@action)}
};
declare function vm:move($phase as xs:string,$signal as xs:string,$i as xs:integer) as map(*) {
  if ($i gt array:size($vm:moves)) then map{"from":$phase,"signal":$signal,"phase":$phase,"action":"reject"}
  else let $m:=$vm:moves($i) return if ($m?from eq $phase and $m?signal eq $signal) then $m else vm:move($phase,$signal,$i+1)
};

declare function vm:value($kind as xs:string,$text as xs:string,$num as xs:integer) as map(*) {
  map{"kind":$kind,"text":$text,"num":$num,"items":[],"keys":[]}
};
declare function vm:fault($s as map(*),$why as xs:string) as map(*) {
  map:put(map:put($s,"phase","failed"),"reason",$why)
};
declare function vm:push($s as map(*),$v as map(*)) as map(*) {
  map:put($s,"stack",array:append($s?stack,$v))
};
declare function vm:drop($s as map(*),$n as xs:integer) as map(*) {
  map:put($s,"stack",array:subarray($s?stack,1,array:size($s?stack) - $n))
};
declare function vm:find($locals as array(*),$name as xs:string,$i as xs:integer) as xs:integer {
  if ($i eq 0) then 0 else if ($locals($i)?name eq $name) then $i else vm:find($locals,$name,$i - 1)
};
declare function vm:key($keys as array(*),$name as xs:string,$i as xs:integer) as xs:integer {
  if ($i eq 0) then 0 else if ($keys($i) eq $name) then $i else vm:key($keys,$name,$i - 1)
};
declare function vm:truth($v as map(*)) as xs:boolean {
  $v?kind eq "bool" and $v?num ne 0
};
declare function vm:equal($a as map(*),$b as map(*)) as xs:boolean {
  $a?kind eq $b?kind and $a?text eq $b?text and $a?num eq $b?num
};
declare function vm:has($items as array(*),$x as map(*),$i as xs:integer) as xs:boolean {
  if ($i eq 0) then false() else if (vm:equal($items($i),$x)) then true() else vm:has($items,$x,$i - 1)
};
declare function vm:unique($a as array(*),$i as xs:integer,$acc as array(*)) as array(*) {
  if ($i gt array:size($a)) then $acc
  else vm:unique($a,$i+1,if (vm:has($acc,$a($i),array:size($acc))) then $acc else array:append($acc,$a($i)))
};
declare function vm:get($a as map(*),$k as map(*)) as map(*) {
  if ($a?kind eq "array" and $k?kind eq "int" and $k?num lt array:size($a?items)) then $a?items($k?num+1)
  else if ($a?kind eq "array" and $k?text eq "length") then vm:value("int","",array:size($a?items))
  else let $i:=vm:key($a?keys,$k?text,array:size($a?keys))
       return if ($a?kind eq "record" and $k?kind eq "str" and $i gt 0) then $a?items($i) else vm:value("null","",0)
};
declare function vm:write($a as map(*),$k as xs:string,$v as map(*)) as map(*) {
  let $i:=vm:key($a?keys,$k,array:size($a?keys))
  return if ($i gt 0) then map:put($a,"items",array:put($a?items,$i,$v))
  else map:put(map:put($a,"keys",array:append($a?keys,$k)),"items",array:append($a?items,$v))
};
declare function vm:bind($s as map(*),$name as xs:string,$v as map(*),$mutable as xs:boolean) as map(*) {
  map:put($s,"locals",array:append($s?locals,map{"name":$name,"value":$v,"mutable":$mutable}))
};
declare function vm:iter($op as map(*),$s as map(*),$a as map(*)) as map(*) {
  let $base:=vm:drop($s,1)
  return if ($a?kind ne "array") then vm:fault($s,"type")
  else if (array:size($a?items) eq 0) then
    let $end:=map:put($base,"pc",$s?pc+$op?amount)
    return if ($op?op eq "foreach") then $end else vm:push($end,vm:value("array","vm",$s?fuel))
  else let $frame:=map{"items":$a?items,"at":1,"values":[],"base":array:size($s?locals)}
       return vm:bind(map:put($base,"loops",array:append($s?loops,$frame)),$op?name,$a?items(1),false())
};
declare function vm:next($op as map(*),$s as map(*)) as map(*) {
  let $n:=array:size($s?loops), $f:=$s?loops($n), $local:=$s?locals($f?base+1),
      $v:=if ($op?name eq "foreach") then vm:value("null","",0) else $s?stack(array:size($s?stack)),
      $acc:=if ($op?name eq "collect") then array:append($f?values,$v)
            else if ($op?name eq "select" and vm:truth($v)) then array:append($f?values,$f?items($f?at)) else $f?values,
      $base:=map:put(if ($op?name eq "foreach") then $s else vm:drop($s,1),"locals",array:subarray($s?locals,1,$f?base))
  return if ($f?at eq array:size($f?items)) then
    let $end:=map:put($base,"loops",array:subarray($s?loops,1,$n - 1))
    return if ($op?name eq "foreach") then $end else vm:push($end,map:put(vm:value("array","vm",$s?fuel),"items",$acc))
  else let $frame:=map:put(map:put($f,"at",$f?at+1),"values",$acc),
           $back:=map:put(map:put($base,"pc",$s?pc - $op?amount),"loops",array:put($s?loops,$n,$frame))
       return vm:bind($back,$local?name,$f?items($f?at+1),false())
};
declare function vm:binary($i as map(*),$s as map(*),$a as map(*),$b as map(*)) as map(*) {
  let $base:=vm:drop($s,2)
  return if ($i?op eq "eq") then vm:push($base,vm:value("bool","",if (vm:equal($a,$b)) then 1 else 0))
  else if ($i?op eq "get" and (($a?kind eq "record" and $b?kind eq "str") or ($a?kind eq "array" and ($b?kind eq "int" or ($b?kind eq "str" and $b?text eq "length"))))) then vm:push($base,vm:get($a,$b))
  else if ($i?op eq "includes" and $a?kind eq "array") then vm:push($base,vm:value("bool","",if (vm:has($a?items,$b,array:size($a?items))) then 1 else 0))
  else if ($i?op eq "append" and $a?kind eq "array") then vm:push($base,map:put(vm:value("array","vm",$s?fuel),"items",array:append($a?items,$b)))
  else vm:fault($s,"type")
};
declare function vm:step($i as map(*),$s as map(*)) as map(*) {
  let $op:=$i?op,$n:=array:size($s?stack),$v:=if ($n gt 0) then $s?stack($n) else vm:value("null","",0)
  return if ($op eq "int" or $op eq "str") then vm:push($s,vm:value($op,if ($op eq "str") then $i?name else "",$i?amount))
  else if ($op eq "array" or $op eq "record") then vm:push($s,vm:value($op,"vm",$s?fuel))
  else if ($op eq "load") then
    let $k:=vm:find($s?locals,$i?name,array:size($s?locals))
    return if ($k gt 0) then vm:push($s,$s?locals($k)?value)
    else if ($i?name eq "true" or $i?name eq "false") then vm:push($s,vm:value("bool","",if ($i?name eq "true") then 1 else 0))
    else if ($i?name eq "null") then vm:push($s,vm:value("null","",0)) else vm:fault($s,"binding")
  else if ($op eq "enter") then map:put($s,"scopes",array:append($s?scopes,array:size($s?locals)))
  else if ($op eq "exit") then let $k:=array:size($s?scopes) return
    map:put(map:put($s,"scopes",array:subarray($s?scopes,1,$k - 1)),"locals",array:subarray($s?locals,1,$s?scopes($k)))
  else if ($op eq "invalid-int" or (($op eq "when" or $op eq "not" or ($op eq "next" and $i?name eq "select")) and $v?kind ne "bool")) then vm:fault($s,"type")
  else if ($op eq "next") then vm:next($i,$s)
  else if ($op eq "back") then map:put($s,"pc",$s?pc - $i?amount)
  else if ($n eq 0) then vm:fault($s,"stack")
  else if ($op eq "const" or $op eq "bind") then
    let $scope:=if (array:size($s?scopes) eq 0) then 0 else $s?scopes(array:size($s?scopes))
    return if (vm:find($s?locals,$i?name,array:size($s?locals)) gt $scope) then vm:fault($s,"binding")
    else vm:bind(vm:drop($s,1),$i?name,$v,$op eq "bind")
  else if ($op eq "store") then let $k:=vm:find($s?locals,$i?name,array:size($s?locals))
    return if ($k eq 0 or not($s?locals($k)?mutable)) then vm:fault($s,"binding")
    else map:put(vm:drop($s,1),"locals",array:put($s?locals,$k,map:put($s?locals($k),"value",$v)))
  else if ($op eq "when") then map:put(vm:drop($s,1),"pc",if (vm:truth($v)) then $s?pc else $s?pc+$i?amount)
  else if ($op eq "if-null") then if ($v?kind eq "null") then vm:drop($s,1) else map:put($s,"pc",$s?pc+$i?amount)
  else if ($op eq "foreach" or $op eq "collect" or $op eq "select") then vm:iter($i,$s,$v)
  else if ($op eq "done") then let $m:=vm:move($s?phase,"return",1)
    return if ($m?action eq "publish") then map:put(map:put(vm:drop($s,1),"phase",$m?phase),"value",$v) else vm:fault($s,"transition")
  else if ($op eq "request") then let $m:=vm:move($s?phase,"effect",1) return
    if ($m?action ne "yield") then vm:fault($s,"transition") else if ($s?quota eq 0) then vm:fault($s,"request-limit")
    else if ($v?kind ne "record") then vm:fault($s,"type")
    else map:put(map:put(map:put(map:put(map:put(vm:drop($s,1),"phase",$m?phase),"name",$i?name),
                 "value",$v),"ticket",$s?ticket+1),"quota",$s?quota - 1)
  else if ($op eq "not") then vm:push(vm:drop($s,1),vm:value("bool","",if (vm:truth($v)) then 0 else 1))
  else if ($op eq "size" and $v?kind eq "array") then vm:push(vm:drop($s,1),vm:value("int","",array:size($v?items)))
  else if ($op eq "unique" and $v?kind eq "array") then vm:push(vm:drop($s,1),map:put(vm:value("array","vm",$s?fuel),"items",vm:unique($v?items,1,[])))
  else if ($op eq "put" and $n ge 3) then
    let $a:=$s?stack($n - 2), $k:=$s?stack($n - 1)
    return if ($a?kind ne "record" or $k?kind ne "str" or vm:key($a?keys,$k?text,array:size($a?keys)) gt 0)
      then vm:fault($s,"type")
      else vm:push(vm:drop($s,3),map:put(map:put(vm:write($a,$k?text,$v),"text","vm"),"num",$s?fuel))
  else if ($n ge 2) then vm:binary($i,$s,$s?stack($n - 1),$v) else vm:fault($s,"type")
};
declare function vm:walk($program as array(*),$s as map(*)) as map(*) {
  if ($s?phase ne "running") then $s
  else if ($s?fuel eq 0) then vm:fault($s,"budget")
  else if ($s?pc gt array:size($program)) then vm:fault($s,"missing-return")
  else vm:walk($program,vm:step($program($s?pc),map:put(map:put($s,"pc",$s?pc+1),"fuel",$s?fuel - 1)))
};
declare function vm:run($message as map(*)) as map(*) {
  let $s:=$message?state, $signal:=$message?signal, $m:=vm:move($s?phase,$signal,1)
  return if ($m?action eq "initialize")
    then vm:walk($message?program,vm:bind(map:put($s,"phase",$m?phase),"input",$message?value,false()))
  else if ($s?phase ne "waiting" or $message?ticket ne $s?ticket) then $s
  else if ($m?action eq "refuse") then vm:fault($s,"denied")
  else if ($m?action eq "accept") then vm:walk($message?program,vm:push(map:put($s,"phase",$m?phase),$message?value))
  else $s
};
