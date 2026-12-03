module namespace p="urn:portable:pack";
import module namespace g="urn:example:argv-language" at "../../boundary-compile/argv/language.xqm";

declare variable $p:config := let $a:=doc("../app.xml")/application, $s:=$a/syntax
  let $p:=g:prepare($s,doc(resolve-uri($a/pipeline/project/@stylesheet,base-uri($a)))/*,
                    unparsed-text(resolve-uri($s/jobs/@grammar,base-uri($a))))
  return map{"flag":array{$s/flag/spelling/string()}, "end":string($s/end/@word),
    "word":string($s/jobs/@word), "prefix":concat($s/jobs/@word,$s/jobs/@separator),
    "min":xs:integer($p/number/@min), "max":xs:integer($p/number/@max),
    "width":xs:integer($p/number/decimal/@max-digits),"default":xs:integer($p/@default),
    "last":$p/@jobs-update="last"};

declare function p:number($digits as array(*),$i as xs:integer,$n as xs:integer) as xs:integer {
  if ($i gt array:size($digits)) then $n
  else let $c:=$digits($i) return
    if ($c lt 48 or $c gt 57) then 4294967295
    else p:number($digits,$i+1,10*$n+($c - 48))
};
declare function p:error($s as map(*),$code as xs:string,$i as xs:integer,$offset as xs:integer) as map(*) {
  map:put(map:put(map:put($s,"code",$code),"word",$i),"offset",$offset)
};
declare function p:scan($words as array(*),$i as xs:integer,$s as map(*),$rest as xs:boolean,$seen as xs:boolean) as map(*) {
  if ($i gt array:size($words)) then $s
  else let $w:=$words($i), $cfg:=$p:config
  return if ($rest) then p:scan($words,$i+1,map:put($s,"files",array:append($s?files,$i)),true(),$seen)
  else if ($w eq $cfg?end) then p:scan($words,$i+1,$s,true(),$seen)
  else if ($w = $cfg?flag?*) then p:scan($words,$i+1,if ($s?verbose) then $s else map:put($s,"verbose",true()),false(),$seen)
  else if ($w eq $cfg?word or starts-with($w,$cfg?prefix)) then
    if ($w eq $cfg?word and $i eq array:size($words)) then p:error($s,"missing-jobs",$i,string-length($cfg?word))
    else let $attached:=$w ne $cfg?word
         let $j:=if ($attached) then $i else $i+1
         let $off:=if ($attached) then string-length($cfg?prefix) else 0
         let $text:=if ($attached) then substring-after($w,$cfg?prefix) else $words($j)
         let $digits:=array{string-to-codepoints($text)}
         let $n:=if (array:size($digits) eq 0 or array:size($digits) gt $cfg?width) then 4294967295 else p:number($digits,1,0)
         return if ($n eq 4294967295) then p:error($s,"jobs-syntax",$j,$off)
                else if ($n lt $cfg?min or $n gt $cfg?max) then p:error($s,"jobs-range",$j,$off)
                else p:scan($words,$j+1,if ($cfg?last or not($seen)) then map:put($s,"jobs",$n) else $s,false(),true())
  else if ($w ne "-" and starts-with($w,"-")) then p:error($s,"unknown-option",$i,0)
  else p:scan($words,$i+1,map:put($s,"files",array:append($s?files,$i)),false(),$seen)
};
declare function p:parse($words as array(*)) as map(*) {
  p:scan($words,1,map{"code":"","word":0,"offset":0,"verbose":false(),"jobs":$p:config?default,"files":[]},false(),false())
};
