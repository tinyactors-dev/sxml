declare namespace sm = "http://www.sitemaps.org/schemas/sitemap/0.9";
let $root := /sm:urlset
return
  if (empty($root) or (some $u in $root/sm:url satisfies
      (count($u/sm:loc) ne 1 or normalize-space($u/sm:loc) eq "")))
  then error(xs:QName("INVALID-SITEMAP"), "Expected a sitemap urlset with one loc per url")
  else serialize(array { $root/sm:url/sm:loc ! normalize-space(.) }, map { "method": "json" })
