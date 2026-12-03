module namespace h="urn:h2:stream";
declare variable $h:magic := array {string-to-codepoints("PRI * HTTP/2.0&#13;&#10;&#13;&#10;SM&#13;&#10;&#13;&#10;")};
declare variable $h:opening := let $w:=doc("../../../../h2-parser/wire.xml")/wire return
  map{"type":xs:integer($w/opening/@type),"reject":xs:integer($w/opening/@reject-flag),"next":xs:integer($w/fragments/@next),
      "end":xs:integer($w/fragments/@end-flag),"begin":array{tokenize($w/fragments/@begin," ") ! xs:integer(.)}};
declare variable $h:rules := array {
  for $f at $i in doc("../../../../h2-parser/wire.xml")/wire/frames/frame
  return if (xs:integer($f/@type) ne $i - 1) then error((),"expected dense frame type numbers")
  else map{"stream":string($f/@stream),"size":xs:integer(($f/@size,4294967295)[1]),
    "minimum":xs:integer(($f/@min,0)[1]),"multiple":xs:integer(($f/@multiple,1)[1]),
    "ack":xs:integer(($f/@empty-flag,0)[1]),"err":if ($f/@size-error="stream") then 262 else 6}
};
declare function h:frame($at as xs:integer,$type as xs:integer,$flags as xs:integer,$id as xs:integer,$code as xs:integer) as map(*) {
  map{"offset":$at,"kind":$type,"flags":$flags,"stream":$id,"payload":[],"status":$code}
};
declare function h:init($client as xs:boolean) as map(*) {
  map{"phase":"header","preface":if ($client) then 0 else 24,"first":true(),"pending":0,"total":0,
    "start":0,"maximum":16384,"length":0,"partial":[],"frame":h:frame(0,0,0,0,0),"frames":[],"status":0,"offset":0}
};
declare function h:stop($s as map(*),$code as xs:integer) as map(*) {
  map:put(map:put(map:put($s,"phase","closed"),"offset",$s?start),"status",$code)
};
declare function h:guard($s as map(*),$n as xs:integer,$kind as xs:integer,$flags as xs:integer,$id as xs:integer) as xs:integer {
  if ($s?first and ($kind ne $h:opening?type or ($flags idiv $h:opening?reject) mod 2 eq 1)) then 1
  else if ($n gt $s?maximum) then 6
  else if (if ($s?pending gt 0) then ($kind ne $h:opening?next or $id ne $s?pending) else $kind eq $h:opening?next) then 1
  else if ($kind ge array:size($h:rules)) then 0
  else let $r:=$h:rules($kind+1)
       return if (($r?stream eq "zero" and $id gt 0) or ($r?stream eq "nonzero" and $id eq 0)) then 1
       else if (($r?size ne 4294967295 and $n ne $r?size) or $n lt $r?minimum or $n mod $r?multiple ne 0
               or ($r?ack gt 0 and ($flags idiv $r?ack) mod 2 gt 0 and $n ne 0)) then $r?err else 0
};
declare function h:header($s as map(*),$b as array(*)) as map(*) {
  let $n:=($b(1)*256+$b(2))*256+$b(3),$kind:=$b(4),$flags:=$b(5),
      $id:=((($b(6) mod 128)*256+$b(7))*256+$b(8))*256+$b(9),$status:=h:guard($s,$n,$kind,$flags,$id)
  return if ($status ne 0 and $status ne 262) then h:stop($s,$status)
    else let $pending:=if (($kind = $h:opening?begin?* or $kind eq $h:opening?next) and ($flags idiv $h:opening?end) mod 2 eq 0) then $id else 0
    return map:put(map:put(map:put(map:put(map:put(map:put($s,"first",false()),"pending",$pending),"phase","payload"),
                  "frame",h:frame($s?start,$kind,$flags,$id,$status)),"length",$n),"partial",[])
};
declare function h:consume($s as map(*),$data as array(*),$i as xs:integer) as map(*) {
  if ($s?phase eq "closed") then $s
  else if ($s?phase eq "payload" and array:size($s?partial) eq $s?length) then
    let $f:=map:put($s?frame,"payload",$s?partial),$frames:=if ($f?kind lt array:size($h:rules)) then array:append($s?frames,$f) else $s?frames
    return h:consume(map:put(map:put(map:put(map:put($s,"frames",$frames),"partial",[]),"phase","header"),"start",$s?total),$data,$i)
  else if ($i gt array:size($data)) then map:put($s,"offset",$s?total)
  else if ($s?preface lt 24) then
    if ($data($i) ne $h:magic($s?preface+1)) then h:stop(map:put($s,"start",$s?total),1)
    else h:consume(map:put(map:put(map:put($s,"preface",$s?preface+1),"total",$s?total+1),"start",$s?total+1),$data,$i+1)
  else let $need:=(if ($s?phase eq "header") then 9 else $s?length) - array:size($s?partial),
           $left:=array:size($data) - $i + 1,$take:=if ($left lt $need) then $left else $need,
           $part:=array:subarray($data,$i,$take),
           $all:=if (array:size($s?partial) eq 0) then $part else array{($s?partial?*, $part?*)},
           $next:=map:put(map:put($s,"partial",$all),"total",$s?total+$take)
       return h:consume(if ($s?phase eq "header" and array:size($all) eq 9) then h:header($next,$all) else $next,$data,$i+$take)
};
declare function h:run($m as map(*)) as map(*) {
  let $cmd:=$m?command, $s:=map:put(map:put($m?state,"frames",[]),"status",0)
  return if ($cmd eq "client" or $cmd eq "server") then h:init($cmd eq "client")
  else if ($s?phase eq "closed") then map:put($s,"status",512)
  else if ($cmd eq "feed") then h:consume($s,$m?bytes,1)
  else if ($cmd eq "finish") then h:stop($s,if ($s?first or $s?pending gt 0 or array:size($s?partial) gt 0 or $s?phase eq "payload") then 256 else 0)
  else if ($cmd eq "limit" and $m?limit ge 16384 and $m?limit le 16777215) then map:put($s,"maximum",$m?limit)
  else map:put($s,"status",512)
};
