import module namespace p = "urn:sxml:example:indexed-pages" at "pages.xqm";
declare namespace file = "http://expath.org/ns/file";

declare option output:method "text";
declare variable $manifest as xs:string external;

let $index := p:manifest($manifest)
let $entries := p:entries($index, $index/block)
return
  if (count(distinct-values($index/block/@href)) ne count($index/block)
      or count(distinct-values($entries/@href)) ne count($entries)
      or (some $entry in $entries satisfies
          (not($entry/@count castable as xs:positiveInteger)
           or empty($entry/range)
           or (some $range in $entry/range satisfies xs:integer($range/@min) gt xs:integer($range/@max))
           or file:size(file:path-to-native(p:page-uri($index, $entry))) le 0)))
  then error((), "Incomplete or invalid page manifest")
  else count($entries)
