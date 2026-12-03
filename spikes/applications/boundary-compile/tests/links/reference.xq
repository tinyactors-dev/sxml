declare namespace check="urn:example:sitemap-check";
declare function check:report($listed as xs:boolean) as xs:boolean { not($listed) };
declare function check:missing($index as map(*), $links as map(*)*) as map(*)* {
  $links[check:report(map:contains($index, ?target))]
};
declare variable $case external;
let $data := json-doc($case)
let $pages := map:merge($data?keys?* ! map:entry(., true()))
return serialize(array { for $link in check:missing($pages, $data?links?*)
  return map:put($link, "source", $data?source) }, map{"method":"json"})
