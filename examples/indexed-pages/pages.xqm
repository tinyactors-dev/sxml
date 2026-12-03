module namespace p = "urn:sxml:example:indexed-pages";

declare namespace exi = "urn:sxml:exi";

declare function p:manifest($uri as xs:string) as element(index) {
  let $index := doc($uri)/index
  return
    if (count($index) eq 1 and $index/@version = "2" and $index/@codec = ("xml", "exi")
        and $index/@key castable as xs:NCName and $index/@profile = ("generic", "osm"))
    then $index
    else error((), "Unsupported page manifest: " || $uri)
};

declare function p:entries($index as element(index), $blocks as element(block)*) as element(entry)* {
  for $block in $blocks
  let $href := string($block/@href)
  return
    if (not(matches($href, "^directory-[0-9]+[.]xml$")))
    then error((), "Invalid directory filename: " || $href)
    else let $directory := doc(resolve-uri($href, base-uri($index)))/entries
         return
           if (count($directory) eq 1 and count($directory/entry) eq xs:integer($block/@count))
           then $directory/entry
           else error((), "Directory entry count differs from the manifest: " || $href)
};

declare function p:lookup-ranges($ranges as element(range)*, $kind as xs:QName, $id as xs:integer)
    as element(range)* {
  $ranges[@name = local-name-from-QName($kind)][@ns = namespace-uri-from-QName($kind)]
         [xs:integer(@min) le $id and xs:integer(@max) ge $id]
};

declare function p:page-uri($index as element(index), $entry as element(entry)) as xs:string {
  let $href := string($entry/@href)
  return
    if (matches($href, "^page-[0-9]+[.](xml|exi)$") and ends-with($href, "." || $index/@codec))
    then string(resolve-uri($href, base-uri($index)))
    else error((), "Invalid page filename: " || $href)
};

declare function p:read($index as element(index), $entry as element(entry)) as element()* {
  let $uri := p:page-uri($index, $entry)
  let $page := (if ($index/@codec = "exi")
                then exi:parse(unparsed-binary($uri), ())
                else doc($uri))/page
  return
    if (count($page) eq 1 and count($page/*) eq xs:integer($entry/@count))
    then $page/*
    else error((), "Page record count differs from the manifest: " || $uri)
};

declare function p:lookup($index as element(index), $kind as xs:QName, $id as xs:integer) as map(*) {
  let $key := QName("", $index/@key)
  let $blocks := $index/block[p:lookup-ranges(range, $kind, $id)]
  let $entries := p:entries($index, $blocks)[p:lookup-ranges(range, $kind, $id)]
  return map {
    "blocks": $blocks,
    "entries": $entries,
    "nodes": for $entry in $entries
             return p:read($index, $entry)[node-name(.) eq $kind]
                    [@*[node-name(.) eq $key] ! xs:integer(.) = $id]
  }
};

declare function p:way-prefix($entries as element()*, $start as xs:integer, $need as xs:integer)
    as element()* {
  if ($start gt count($entries) or $need le 0) then ()
  else ($entries[$start], p:way-prefix($entries, $start + 1, $need - xs:integer($entries[$start]/@primary)))
};

(: First index whose value is at least the requested key, or size + 1. :)
declare function p:lower-bound($ids as array(xs:integer), $key as xs:integer,
                               $begin as xs:integer, $end as xs:integer) as xs:integer {
  if ($begin ge $end) then $begin
  else let $middle := ($begin + $end) idiv 2
       return if ($ids($middle) lt $key)
              then p:lower-bound($ids, $key, $middle + 1, $end)
              else p:lower-bound($ids, $key, $begin, $middle)
};

declare function p:intersects($range as element(range), $ids as array(xs:integer)) as xs:boolean {
  let $size := array:size($ids)
  let $first := p:lower-bound($ids, xs:integer($range/@min), 1, $size + 1)
  return if ($first gt $size) then false() else $ids($first) le xs:integer($range/@max)
};

declare function p:join($index as element(index)) as map(*) {
  if ($index/@profile ne "osm" or $index/@key ne "id") then error((), "Join requires the OSM profile keyed by id")
  else
    let $way-blocks := p:way-prefix($index/block[xs:integer(@primary) gt 0], 1, 32)
    let $way-entries := p:entries($index, $way-blocks)
    let $way-pages := p:way-prefix($way-entries[xs:integer(@primary) gt 0], 1, 32)
    let $way-data := for $entry in $way-pages return p:read($index, $entry)
    let $ways := $way-data[self::way][tag[@k = "highway"][@v = "primary"]][position() le 32]
    let $refs := distinct-values($ways/nd/@ref ! xs:integer(.))
    let $ordered := array {sort($refs)}
    let $node-blocks := $index/block[range[@name = "node" and @ns = ""][p:intersects(., $ordered)]]
                                   [not(@href = $way-blocks/@href)]
    let $node-entries := ($way-entries, p:entries($index, $node-blocks))
    let $node-pages := $node-entries[range[@name = "node" and @ns = ""][p:intersects(., $ordered)]]
                                   [not(@href = $way-pages/@href)]
    let $ids := map:merge($refs ! map:entry(., true()))
    let $nodes := for $entry in $node-pages
                  return p:read($index, $entry)[self::node][map:contains($ids, xs:integer(@id))]
    (: A page that held ways can also contain nodes. Reuse its decoded records. :)
    let $matched := ($nodes, $way-data[self::node][map:contains($ids, xs:integer(@id))])
    return map {
      "blocks": ($way-blocks, $node-blocks),
      "entries": ($way-pages, $node-pages),
      "text": string-join((
        "ways=" || count($ways),
        "distinct-refs=" || count($refs),
        "resolved=" || count($matched),
        "latitude-total=" || sum($matched/@lat ! xs:decimal(.)),
        "longitude-total=" || sum($matched/@lon ! xs:decimal(.))
      ), codepoints-to-string(10))
    }
};
