module namespace p = "urn:compiler:word-patterns";
declare function p:rest() {
  for $j in ($i + 1) to $length return <file word="{$j}"/>
};
declare function p:advance() {
  (p:hole("event"), pack:scan($words, $i + p:hole("stride"), $length))
};
declare function p:file() { <file word="{$i}"/> };
declare function p:verbose() { <verbose/> };
declare function p:reject() { pack:error(p:hole("code"), $i, p:hole("offset")) };
declare function p:endword() { string($pack:syntax/end/@word) };
declare function p:flags() { $pack:syntax/flag/spelling };
declare function p:read() {
  if ($w eq $opt and $i eq $length) then pack:error(p:hole("missing"),$i,string-length($opt))
  else let $attached := $w ne $opt
       let $j := if ($attached) then $i else $i + 1
       let $value := if ($attached) then substring-after($w,$prefix) else $words[$j]
       let $offset := if ($attached) then string-length($prefix) else 0
       let $event := pack:jobs($value,$j,$offset)
       return if ($event/self::diagnostic) then $event else ($event, pack:scan($words,$j+1,$length))
};
declare function p:min() { xs:integer($pack:syntax/jobs/@min) };
declare function p:max() { xs:integer($pack:syntax/jobs/@max) };
