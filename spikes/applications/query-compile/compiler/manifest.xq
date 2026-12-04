import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
declare function local:members($i,$stack) {
 for $n in $i/*
 return if ($n/self::include) then
   let $uri:=string(resolve-uri($n/@source,base-uri($n)))
   return if ($uri=$stack) then error((),'Cyclic interface include: '||$uri)
          else local:members(exactly-one(doc($uri)/application/interface),($stack,$uri))
 else if ($n/self::resource) then <resource uri="{$n/@uri}" source="{resolve-uri($n/@source,base-uri($n))}"/>
 else $n
};
let $a:=exactly-one(/application),$i:=exactly-one($a/interface),
    $members:=local:members($i,string(document-uri(/))),$f:=$members[self::function],$r:=$members[self::record],
    $public:=exactly-one($f[@name=$i/@entry]),$params:=tokenize($public/@params,'\s+'),$mem:=$members[self::memory]
return if (count(distinct-values($f/@name)) ne count($f) or count(distinct-values($r/@name)) ne count($r)
   or (some $record in $r satisfies count(distinct-values($record/field/@name)) ne count($record/field))
   or (if ($i/@input) then not(deep-equal($r[@name=$i/@input]/field/@type/string(),$params)) else count($params) ne 1)
   or count($mem) gt 1 or ($mem and (xs:integer($mem/@maximum-pages) gt 65535 or xs:integer($mem/@initial-pages) gt xs:integer($mem/@maximum-pages))))
 then error((),'Invalid or ambiguous boundary layout')
 else if (count($members[self::maps]) gt 1 or $members[self::maps]/(@internal-native|@internal-javascript)='host-table' or
   ($members[self::maps]/@native='host' and (some $t in (string(($i/@input,$public/@params)[1]),string($public/@result))
       satisfies m:has-map(if (starts-with($t,'map:')) then substring-after($t,':') else $t,<interface>{$r}</interface>,()))) or
   $a/stylesheet/(@initial-mode|@input) or $a/stylesheet/static-param) then
   error((),'This application requires checked lowering that is pending migration to XML')
 else <application><interface>{$i/@*,$members}</interface>{$a/* except $i}</application>
