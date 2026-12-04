module namespace xb="urn:sxml:compiler:binary";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

declare namespace bin="http://expath.org/ns/binary";

declare function xb:literal($type,$hex,$steps) {
 ir:val($type,$steps,<table-ref name="binary-{upper-case($hex)}"/>)
};
declare function xb:table($name) {
 let $bytes:=bin:to-octets(xs:base64Binary(xs:hexBinary(substring-after($name,'binary-')))),
     $n:=count($bytes)
 return <table name="{$name}" size="{$n+1}" words="{string-join(($n,$bytes) ! string(.),' ')}"/>
};

declare function xb:inc($name) {
 <set name="{$name}"><add>{ir:reg($name),ir:lit(1)}</add></set>
};
declare function xb:digit($b64) {
 let $cp:=ir:reg('cp'),$ranges:=if ($b64) then ([65,90,0],[97,122,26],[48,57,52],[43,43,62],[47,47,63])
                                   else ([48,57,0],[65,70,10],[97,102,10])
 return <function name="{if ($b64) then 'base64_digit' else 'hex_digit'}" params="cp">{
   for $r in $ranges return <if><and><ge>{$cp,ir:lit($r(1))}</ge><le>{$cp,ir:lit($r(2))}</le></and>
       <return><add><sub>{$cp,ir:lit($r(1))}</sub>{ir:lit($r(3))}</add></return></if>
 }<return><fail>{ir:lit(112)}</fail></return></function>
};
declare function xb:decode($b64) {
 let $name:=if ($b64) then 'base64' else 'hex',$text:=ir:reg('text'),$out:=ir:reg('out'),$cp:=ir:reg('cp'),
     $n:=ir:reg('n'),$i:=ir:reg('i'),$count:=ir:reg('count'),$position:=ir:reg('position'),
     $word:=ir:reg('word'),$pad:=ir:reg('pad'),$zero:=ir:lit(0),$one:=ir:lit(1),
     $bad:=<return><fail>{ir:lit(112)}</fail></return>,
     $append:=function($byte){(xb:inc('count'),<write><add>{$out,$count}</add>{$byte}</write>)}
 return <function name="decode_{$name}" params="source">
   <let name="text">{if ($b64) then ir:reg('source') else ir:call('normalize_space',ir:reg('source'))}</let>
   <let name="n">{ir:read($text,0)}</let>
   <let name="out"><alloc><add>{if ($b64) then <mul><div>{$n,ir:lit(4)}</div>{ir:lit(3)}</mul> else <div>{$n,ir:lit(2)}</div>,$one}</add></alloc></let>
   <let name="count">{$zero}</let><let name="i">{$zero}</let><let name="word">{$zero}</let><let name="position">{$zero}</let>
   {if ($b64) then <let name="pad">{$zero}</let> else ()}
   <while><lt>{$i,$n}</lt>{xb:inc('i')}<let name="cp"><index>{$text,$i}</index></let>
     {if ($b64) then (
       <if><or><eq>{$cp,ir:lit(32)}</eq><or><eq>{$cp,ir:lit(9)}</eq><or><eq>{$cp,ir:lit(10)}</eq><eq>{$cp,ir:lit(13)}</eq></or></or></or><continue/></if>,
       <if><eq>{$cp,ir:lit(61)}</eq>{xb:inc('pad')}<if><gt>{$pad,ir:lit(2)}</gt>{$bad}</if><continue/></if>,
       <if>{$pad,$bad}</if>) else ()}
     <set name="word"><add><mul>{$word,ir:lit(if ($b64) then 64 else 16)}</mul>{ir:call($name||'_digit',$cp)}</add></set>{xb:inc('position')}
     <if><eq>{$position,ir:lit(if ($b64) then 4 else 2)}</eq>{
       if ($b64) then ($append(<div>{$word,ir:lit(65536)}</div>),$append(<mod><div>{$word,ir:lit(256)}</div>{ir:lit(256)}</mod>),
                       $append(<mod>{$word,ir:lit(256)}</mod>)) else $append($word)
     }<set name="word">{$zero}</set><set name="position">{$zero}</set></if>
   </while>{
     if ($b64) then <if><or>{$pad,$position}</or>
       <if><ne><add>{$pad,$position}</add>{ir:lit(4)}</ne>{$bad}</if>
       <if><eq>{$pad,ir:lit(2)}</eq><if><mod>{$word,ir:lit(16)}</mod>{$bad}</if>{$append(<div>{$word,ir:lit(16)}</div>)}
         <else><if><mod>{$word,ir:lit(4)}</mod>{$bad}</if>{$append(<div>{$word,ir:lit(1024)}</div>),
               $append(<mod><div>{$word,ir:lit(4)}</div>{ir:lit(256)}</mod>)}</else></if>
     </if> else <if>{$position,$bad}</if>
   }<write>{$out,$count}</write><return>{$out}</return></function>
};
declare function xb:encode($b64) {
 let $name:=if ($b64) then 'base64' else 'hex',$p:=ir:reg('bytes'),$out:=ir:reg('out'),$n:=ir:reg('n'),
     $i:=ir:reg('i'),$used:=ir:reg('used'),$value:=ir:reg('value'),$left:=ir:reg('left'),$zero:=ir:lit(0),$one:=ir:lit(1),
     $symbol:=function($digit){(xb:inc('used'),<write><add>{$out,$used}</add><index>{ir:reg('alphabet')}<add>{$digit,$one}</add></index></write>)},
     $pad:=(xb:inc('used'),<write><add>{$out,$used}</add>{ir:lit(61)}</write>)
 return <function name="encode_{$name}" params="bytes">
   <let name="alphabet"><string value="{if ($b64) then 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/' else '0123456789ABCDEF'}"/></let>
   <let name="n">{ir:read($p,0)}</let><let name="out"><alloc><add>{if ($b64)
      then <mul><div><add>{$n,ir:lit(2)}</add>{ir:lit(3)}</div>{ir:lit(4)}</mul> else <mul>{$n,ir:lit(2)}</mul>,$one}</add></alloc></let>
   <let name="used">{$zero}</let><let name="i">{$zero}</let>
   <while><lt>{$i,$n}</lt><let name="left"><sub>{$n,$i}</sub></let>{xb:inc('i')}
     <let name="value"><index>{$p,$i}</index></let>{
     if (not($b64)) then ($symbol(<div>{$value,ir:lit(16)}</div>),$symbol(<mod>{$value,ir:lit(16)}</mod>)) else (
       for $k in (2,3) return (<set name="value"><mul>{$value,ir:lit(256)}</mul></set>,
         <if><ge>{$left,ir:lit($k)}</ge>{xb:inc('i')}<set name="value"><add>{$value}<index>{$p,$i}</index></add></set></if>),
       for $factor at $k in (262144,4096,64,1) let $digit:=<mod><div>{$value,ir:lit($factor)}</div>{ir:lit(64)}</mod>
         return if ($k le 2) then $symbol($digit) else <if><ge>{$left,ir:lit($k - 1)}</ge>{$symbol($digit)}<else>{$pad}</else></if>)
   }</while><write>{$out,$used}</write><return>{$out}</return></function>
};
