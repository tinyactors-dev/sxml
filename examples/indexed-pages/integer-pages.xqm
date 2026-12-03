module namespace rows = "urn:sxml:example:integer-pages";

declare namespace file = "http://expath.org/ns/file";
declare namespace bin = "http://expath.org/ns/binary";

(: Half-open binary search over lower bounds of fixed-width directory entries. :)
declare function rows:upper($data as xs:base64Binary, $key as xs:integer,
                            $first as xs:integer, $after as xs:integer) as xs:integer {
  if ($first ge $after) then $first
  else let $middle := ($first + $after) idiv 2
       return if (bin:unpack-integer($data, 16 * $middle, 8, "LE") le $key)
              then rows:upper($data, $key, $middle + 1, $after)
              else rows:upper($data, $key, $first, $middle)
};

declare function rows:positions($data as xs:base64Binary, $key as xs:integer,
                                 $ordered as xs:boolean) as xs:integer* {
  let $count := bin:length($data) idiv 16
  let $positions := if ($ordered) then rows:upper($data, $key, 0, $count) - 1
                     else 0 to ($count - 1)
  return for $position in $positions
         where $position ge 0
         let $offset := $position * 16
         where ($ordered or bin:unpack-integer($data, $offset, 8, "LE") le $key)
               and bin:unpack-integer($data, $offset + 8, 8, "LE") ge $key
         return $position
};

(: Search bytes in C, then only admit matches on row boundaries. :)
declare function rows:matches($data as xs:base64Binary, $key as xs:base64Binary, $width as xs:integer,
                              $begin as xs:integer, $unique as xs:boolean) as xs:integer* {
  let $match := bin:find($data, $begin, $key)
  return if (empty($match)) then ()
         else if ($match mod $width eq 0)
              then ($match, if ($unique) then () else rows:matches($data, $key, $width, $match + $width, false()))
              else rows:matches($data, $key, $width, $match + 1, $unique)
};

declare function rows:directory($path as xs:string, $magic as xs:hexBinary) as map(*) {
  let $data := file:read-binary($path)
  let $size := bin:length($data)
  return if ($size lt 16 or $size mod 16 ne 0 or bin:part($data, 0, 8) ne $magic)
         then error((), "Invalid integer page directory")
         else let $order := bin:unpack-integer($data, 8, 8, "LE")
              return if ($order = (0, 1))
                     then map {"blocks": bin:part($data, 16, $size - 16), "ordered": $order eq 1}
                     else error((), "Invalid integer page ordering flag")
};

declare function rows:lookup($keys as xs:integer*, $layout as map(*)) as array(xs:integer)* {
  let $directory := rows:directory($layout?blocks, $layout?magic)
  let $nodes-size := file:size($layout?records)
  let $pages-size := file:size($layout?pages)
  let $page-bytes := $layout?rows-per-page * $layout?row-width
  let $block-bytes := $layout?pages-per-block * 16
  let $expected-pages := ($nodes-size + $page-bytes - 1) idiv $page-bytes
  return
    if ($nodes-size mod $layout?row-width ne 0 or $pages-size ne 16 * $expected-pages or
        bin:length($directory?blocks) ne 16 * (($expected-pages + $layout?pages-per-block - 1) idiv $layout?pages-per-block))
    then error((), "Integer page files do not match their directory")
    else
      for $key in $keys
      for $block in rows:positions($directory?blocks, $key, $directory?ordered)
      group by $block
      order by $block
      let $block-offset := $block * $block-bytes
      let $page-index := file:read-binary($layout?pages, $block-offset, min(($block-bytes, $pages-size - $block-offset)))
      let $requests :=
        for $id in $key
        for $page in rows:positions($page-index, $id, $directory?ordered)
        group by $page
        order by $page
        return map {"page": $page, "keys": $id}
      let $first := $requests[1]?page
      let $span := $requests[last()]?page - $first + 1
      let $coalesces := count($requests) gt 1 and $span le count($requests) * 8
      let $block-start := $block * $layout?pages-per-block * $page-bytes
      let $window-start := $block-start + $first * $page-bytes
      let $window :=
        if ($coalesces)
        then file:read-binary($layout?records, $window-start, min(($span * $page-bytes, $nodes-size - $window-start)))
        else ()
      return
        for $request in $requests
        let $offset := $block-start + $request?page * $page-bytes
        let $size := min(($page-bytes, $nodes-size - $offset))
        let $data := if ($coalesces) then bin:part($window, $offset - $window-start, $size)
                     else file:read-binary($layout?records, $offset, $size)
        return
          for $lookup in $request?keys
          let $encoded := bin:pack-integer($lookup, 8, "LE")
          for $row in rows:matches($data, $encoded, $layout?row-width, 0, $directory?ordered)
          return array {
            $lookup,
            for $field in $layout?fields?*
            return bin:unpack-integer($data, $row + $field(1), $field(2), "LE")
          }
};
