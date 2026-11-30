declare namespace file = "http://expath.org/ns/file";
declare option output:method "text";

declare variable $editorial as xs:string external;
declare variable $standards as xs:string external;
declare variable $destination as xs:string external;

declare variable $route := "/reference/xsd-reference/";
declare variable $mirror := "/reference/standards/xsd-1.1/";
declare variable $catalog := doc($editorial)/reference;

declare function local:attribute-table($representation as element()) as xs:string+ {
  let $lines := $representation/node() !
    (if (self::*:br) then "&#10;" else replace(string(.), "[\r\n\t]+", " "))
  let $rows :=
    for $line in tokenize(translate(string-join($lines), "&#160;", " "), "&#10;")
    let $line := normalize-space($line)
    where matches($line, "^[A-Za-z][A-Za-z0-9]* =")
    let $name := substring-before($line, " =")
    let $value := tokenize(substring-after($line, " = "), " +: +")
    return "| `" || $name || "` | `" || replace($value[1], "\|", "\\|") ||
           "` | " || (if ($value[2]) then "`" || $value[2] || "`" else "—") || " |"
  return ("| Attribute | Value | Default |", "| --- | --- | --- |", one-or-more($rows))
};

declare function local:source($entry as element(), $document as document-node()) as map(*) {
  let $name := string($entry/@name)
  let $part := local-name($entry/parent::*)
  let $structure := $part = "structures"
  let $id := if ($structure) then "element-" || $name else $name
  let $anchor := exactly-one($document//*[@id = $id])
  let $heading := if ($structure)
                  then $anchor/ancestor::*[*:h3][1]/*:h3
                  else $anchor/parent::*[self::*:h4]
  let $fields :=
    if ($structure) then
      local:attribute-table($anchor/parent::*)
    else
      let $facets := exactly-one($document//*[@id = ($name || "-facets")])/../..
      let $names := distinct-values($facets/*:ul/*:li/*:a[starts-with(@href, "#rf-")]/string())
      return string-join(one-or-more($names) ! ("`" || . || "`"), ", ")
  return map {
    "link": $mirror || $part || "#" || $id,
    "section": normalize-space(exactly-one($heading)),
    "fields": $fields
  }
};

declare function local:page($entry as element(), $source as map(*)) as xs:string {
  let $name := "xs:" || $entry/@name
  let $structure := local-name($entry/parent::*) = "structures"
  let $schema := '<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">' ||
     string($entry/schema) || '</xs:schema>'
  let $example := serialize(map {
    "engine": "xsd",
    "program": $schema,
    "inputXml": string($entry/valid)
  }, map { "method": "json" })
  let $invalid := serialize(string($entry/invalid), map { "method": "json" })
  return string-join((
    "---", "title: " || $name, "---", "",
    '<script setup>',
    'const example = ' || $example,
    'const invalidXml = ' || $invalid,
    '</script>', "",
    '# ' || $name, "",
    string($entry/@summary), "",
    "[XSD reference](" || $route || ")", "",
    "## When to use it", "",
    string($entry/usage), "",
    "## Try it", "",
    string($entry/try), "",
    '<BookExercise :config="example" :invalid-xml="invalidXml" expanded />', "",
    if ($structure) then "## Schema attributes" else "## Constraining facets", "",
    if ($structure) then $source?fields
    else "XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. " || $source?fields, "",
    "W3C XSD 1.1 " || $entry/../@title || " · [" || $source?section || "](" || $source?link || ")", ""
  ), "&#10;")
};

declare function local:index() as xs:string {
  string-join((
    "---", "title: XSD reference", "---", "",
    "# XSD reference", "",
    "Look up an XSD 1.1 construct by what you want to check. Each entry includes an editable schema and passing and failing XML you can validate in your browser.", "",
    for $group in $catalog/*
    return (
      "## " || $group/@title, "",
      string($group/@purpose), "",
      for $entry in $group/entry
      return "- [`xs:" || $entry/@name || "`](" || $route || $entry/@name || ") — " || $entry/@summary,
      ""
    ),
    "[XSD guide](/reference/xsd)", ""
  ), "&#10;")
};

declare function local:sidebar() as xs:string {
  serialize(array {
    map { "text": "XSD guide", "link": "/reference/xsd" },
    map { "text": "XSD reference", "link": $route },
    for $group in $catalog/*
    return map {
      "text": string($group/@title),
      "items": array {
        for $entry in $group/entry
        return map { "text": "xs:" || $entry/@name, "link": $route || $entry/@name }
      }
    }
  }, map { "method": "json", "indent": true() }) || "&#10;"
};

(
  file:write-text($destination || "/index.md", local:index()),
  file:write-text($destination || "/sidebar.json", local:sidebar()),
  for $group in $catalog/*
  let $document := doc($standards || "/" || local-name($group) || ".w3c.txt",
                       map { "trust-external": true() })
  for $entry in $group/entry
  return file:write-text($destination || "/" || $entry/@name || ".md",
                         local:page($entry, local:source($entry, $document)))
)
