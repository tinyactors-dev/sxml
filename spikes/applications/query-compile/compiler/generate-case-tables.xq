(: Regenerate the target data with the same Unicode mappings as SXML.
 : Check whole blocks first. Most of Unicode has no case mappings at all.
 : ASCII is handled directly in the word program. :)
declare function local:table($name,$map-case) {
 let $rows:=for $block in 0 to 4351
   let $start:=max((128,$block*256)),$end:=min((1114111,($block+1)*256 - 1))
   where not($start ge 55296 and $start le 57343)
   let $points:=($start to $end)[not(.=(65534,65535))],
       $text:=codepoints-to-string($points)
   where $map-case($text) ne $text
   for $cp in $points
   let $char:=codepoints-to-string($cp),$mapped:=$map-case($char)
   where $char ne $mapped
   return <row cp="{$cp}" to="{string-join(string-to-codepoints($mapped) ! string(.),' ')}" count="{string-length($mapped)}"/>,
     $base:=1+2*count($rows),
     $extra:=fold-left($rows[xs:integer(@count) gt 1],map{'size':0,'refs':map{},'words':()},function($a,$r){
        map{'size':$a?size+1+xs:integer($r/@count),
            'refs':map:put($a?refs,string($r/@cp),1114112+$base+$a?size),
            'words':($a?words,$r/@count,$r/@to)}
     }),
     $data:=(count($rows),for $r in $rows return ($r/@cp,if ($r/@count=1) then $r/@to else $extra?refs(string($r/@cp))),$extra?words)
 return <table name="{$name}" size="{$base+$extra?size}" words="{string-join($data ! string(.),' ')}"/>
};
<tables>{local:table('upper-case',upper-case#1),local:table('lower-case',lower-case#1)}</tables>
