declare function local:section($section as element(section)) as map(*) {
  map { "title": string($section/@title), "audience": string($section/@audience),
        "body": local:normalize-newlines(string($section)) }
};
declare function local:normalize-newlines($text as xs:string) as xs:string {
  replace($text, '^\s*\n|\n\s*$', '')
};
map {
  "pages": array { /documentation/page ! map {
    "id": string(@id), "title": string(@title), "summary": normalize-space(summary),
    "sections": array { section ! local:section(.) }
  } },
  "glossary": array { /documentation/term ! map {
    "id": string(@id), "name": string(@name), "expansion": string(@expansion),
    "guide": string(@guide), "definition": normalize-space(definition),
    "aliases": array { if (@inline = "yes") then alias ! normalize-space(.) else () }
  } },
  "modules": map:merge(/documentation/module ! map:entry(string(@id), map {
    "title": string(@title), "guide": string(@guide), "body": normalize-space(.)
  })),
  "notes": map:merge(
    for $note in /documentation/note
    for $name in tokenize(normalize-space($note/@names), '\s+')
    return map:entry($name, normalize-space($note)),
    map { "duplicates": "reject" }
  )
}
