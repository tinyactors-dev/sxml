module namespace site="urn:site";
declare function site:check($page as map(*)) as array(*) {
  let $keys := $page?keys?*
  return array {
    for $link in $page?links?*
    where not($link?target = $keys)
    return map {"source":$page?source, "at":$link?at,
                "href":$link?href, "target":$link?target}
  }
};
