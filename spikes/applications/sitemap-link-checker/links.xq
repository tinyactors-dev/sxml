declare namespace h = "http://www.w3.org/1999/xhtml";
declare variable $input external;
let $page := parse-html(unparsed-text($input))
let $base := ($page//h:base[@href][not(ancestor::h:template)])[1]
let $links := $page//*[self::h:a or self::h:area][@href][not(ancestor::h:template)]
return serialize(map {
  "base": $base/@href ! string(.),
  "links": array {
    for $a at $n in $links
    where empty($a/@download)
    return map { "at": $n, "href": string($a/@href) }
  }
}, map { "method": "json" })
