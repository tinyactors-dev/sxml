declare namespace file = "http://expath.org/ns/file";
declare option output:method "text";

declare variable $editorial as xs:string external;
declare variable $standards as xs:string external;
declare variable $destination as xs:string external;

declare variable $route := "/reference/xsd-reference/";
declare variable $mirror := "/reference/standards/xsd-1.1/";
declare variable $structures := doc($standards || "/structures.w3c.txt", map { "trust-external": true() });
declare variable $datatypes := doc($standards || "/datatypes.w3c.txt", map { "trust-external": true() });
declare variable $catalog := (
  <group title="Structures" purpose="Declare elements, model content, and check relationships." kind="structure">{
    doc($editorial || "/xsd-structures.xml")/entries/entry
  }</group>,
  <group title="Datatypes" purpose="Choose how text is interpreted and which values it can represent." kind="datatype">{
    doc($editorial || "/xsd-datatypes.xml")/entries/entry
  }</group>,
  <group title="Constraining facets" purpose="Restrict the values or spellings allowed by an existing datatype." kind="facet">{
    doc($editorial || "/xsd-facets.xml")/entries/entry
  }</group>
);

declare function local:label($entry as element()) as xs:string {
  string(($entry/@label, "xs:" || $entry/@name)[1])
};

declare function local:syntax-lines($representation as element()) as xs:string* {
  let $lines := $representation/node() !
    (if (self::*:br) then "&#10;" else replace(string(.), "[\r\n\t]+", " "))
  return tokenize(translate(string-join($lines), "&#160;", " "), "&#10;") ! normalize-space(.)
};

declare function local:attribute-table($lines as xs:string*) as xs:string+ {
  let $rows :=
    for $line in $lines
    where matches($line, "^[A-Za-z][A-Za-z0-9:-]* *=")
    let $name := normalize-space(substring-before($line, "="))
    let $value := tokenize(normalize-space(substring-after($line, "=")), " +: +")
    return "| `" || $name || "` | `" || replace($value[1], "\|", "\\|") ||
           "` | " || (if ($value[2]) then "`" || $value[2] || "`" else "—") || " |"
  return
    if (exists($rows)) then ("| Attribute | Value | Default |", "| --- | --- | --- |", $rows)
    else "This element has no attributes defined by XSD."
};

declare function local:datatype-anchors() as attribute()* {
  $datatypes//*[@id = ("special-datatypes", "built-in-primitive-datatypes", "ordinary-built-ins")]
    /../..//*:h4/*:a/@id
};

declare function local:anchor-id($entry as element()) as xs:string {
  let $name := $entry/@name
  return string(($entry/@anchor, if ($entry/../@kind = ("structure", "facet")) then "element-" || $name else $name)[1])
};

declare function local:coverage() as empty-sequence() {
  (: element-example illustrates the Recommendation's notation and is not an XSD element. :)
  let $structure-anchors := $structures//*:div[starts-with(@class, "element-syntax")]/*:a[@id ne "element-example"]/@id
  let $facet-anchors := $datatypes//*[@id = "rf-facets"]/../..
    //*:div[starts-with(@class, "element-syntax")]/*:a/@id
  let $expected := ($structure-anchors, local:datatype-anchors(), $facet-anchors, "builtin-ctd", "xsd-error") ! string()
  let $actual := $catalog/entry ! local:anchor-id(.)
  let $slugs := $catalog/entry/@name ! string()
  return
    if (not(deep-equal(sort($expected), sort($actual))) or count($slugs) ne count(distinct-values($slugs ! lower-case(.))))
    then error((), "XSD catalog coverage mismatch. Missing: " || string-join($expected[not(. = $actual)], ", ") ||
      "; extra: " || string-join($actual[not(. = $expected)], ", ") || "; duplicate anchors or routes are also invalid.")
    else ()
};

declare function local:facet-links($facets as element()*) as xs:string? {
  let $names := distinct-values($facets/*:ul/*:li/*:a[starts-with(@href, "#rf-")]/string())
  return if (empty($names)) then () else string-join(
    for $name in $names
    let $slug := if ($name = "assertions") then "assertion" else $name
    return "[`" || $name || "`](" || $route || $slug || ")",
    ", "
  )
};

declare function local:properties($facets as element()*) as xs:string* {
  let $rows :=
    for $name in ("ordered", "bounded", "cardinality", "numeric")
    let $list := $facets//*:li[*:a/@href = ("#rf-" || $name)]
    where exists($list)
    return "| " || $name || " | " || normalize-space($list/*:b) || " |"
  return if (empty($rows)) then () else
    ("## Datatype properties", "", "| Property | Value |", "| --- | --- |", $rows, "")
};

declare function local:source($entry as element()) as map(*) {
  let $id := local:anchor-id($entry)
  let $kind := $entry/../@kind
  let $part := if ($kind = "structure" or $entry/@name = ("anyType", "error")) then "structures" else "datatypes"
  let $document := if ($part = "structures") then $structures else $datatypes
  let $anchor := exactly-one($document//*[@id = $id])
  let $heading :=
    if ($kind = "structure") then $anchor/ancestor::*[*:h3][1]/*:h3
    else if ($kind = "facet") then $anchor/ancestor::*[*:h4][1]/*:h4
    else $anchor/parent::*
  let $syntax := if ($kind = ("structure", "facet")) then local:syntax-lines($anchor/parent::*) else ()
  let $facets := if ($kind = "datatype")
    then $document//*[@id = ($id || "-facets", $entry/@facet-anchor)]/../.. else ()
  return map {
    "link": $mirror || $part || "#" || $id,
    "part": if ($part = "structures") then "Structures" else "Datatypes",
    "section": normalize-space(exactly-one($heading)),
    "fields": if ($kind = "datatype") then local:facet-links($facets) else local:attribute-table($syntax),
    "children": $syntax[starts-with(., "Content:")] ! substring-after(., "Content: "),
    "properties": local:properties($facets)
  }
};

declare function local:schema($entry as element()) as xs:string {
  let $body :=
    if ($entry/constraint) then
      '&#10;  <xs:element name="value"><xs:simpleType>&#10;' ||
      '    <xs:restriction base="xs:' || $entry/constraint/@base || '">&#10;' ||
      '      <xs:' || $entry/@name || ' value="' || $entry/constraint/@value || '"/>&#10;' ||
      '    </xs:restriction>&#10;  </xs:simpleType></xs:element>&#10;'
    else if ($entry/lexical) then '&#10;  <xs:element name="value" type="xs:' || $entry/@name || '"/>&#10;'
    else string($entry/schema)
  return '<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema"' || string($entry/schema/@attributes) ||
    '>' || $body || '</xs:schema>'
};

declare function local:sample($entry as element(), $preset as xs:string) as xs:string {
  if ($entry/lexical) then serialize(<value>{string($entry/lexical/@*[local-name() = $preset])}</value>,
    map { "method": "xml" })
  else string($entry/*[local-name() = $preset])
};

declare function local:exercise($entry as element()) as map(*) {
  map {
    "engine": "xsd",
    "program": local:schema($entry),
    "inputXml": local:sample($entry, "valid"),
    "inlineResources": map:merge(
      for $resource in $entry/resource
      return map:entry(string($resource/@file), string($resource))
    )
  }
};

declare function local:page($entry as element(), $source as map(*)) as xs:string {
  let $name := local:label($entry)
  let $kind := $entry/../@kind
  let $exercise := local:exercise($entry)
  let $alternate := exists($entry/alternate)
  let $other := local:sample($entry, if ($alternate) then "alternate" else "invalid")
  return string-join((
    "---", "title: " || serialize($name, map { "method": "json" }), "---", "",
    '<script setup>',
    'const example = ' || serialize($exercise, map { "method": "json" }),
    'const otherXml = ' || serialize($other, map { "method": "json" }),
    '</script>', "",
    "# " || $name, "",
    string($entry/@summary), "",
    "[XSD reference](" || $route || ")", "",
    "## When to use it", "",
    string($entry/usage), "",
    "## Try it", "",
    string($entry/try), "",
    '<BookExercise :config="example" :alternate-xml="otherXml"' ||
       (if ($alternate) then ' alternate-is-valid' else '') || ' expanded />', "",
    for $resource in $entry/resource
    return ("### Included file `" || $resource/@file || "`", "", "```xml", string($resource), "```", ""),
    if (empty($source?children)) then () else (
      "## Child elements", "",
      "The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.", "",
      "```text", $source?children, "```", ""
    ),
    if (empty($source?fields)) then () else (
      if ($kind = "datatype") then "## Constraining facets" else "## Schema attributes", "",
      if ($kind ne "datatype") then $source?fields
      else "XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. " || $source?fields, ""
    ),
    $source?properties,
    "W3C XSD 1.1 " || $source?part || " · [" || $source?section || "](" || $source?link || ")", ""
  ), "&#10;")
};

declare function local:index() as xs:string {
  string-join((
    "---", "title: XSD reference", "---", "",
    "# XSD reference", "",
    "Look up an XSD 1.1 construct by what you want to check. Each entry includes an editable schema and XML examples you can validate in your browser.", "",
    for $group in $catalog
    return (
      "## " || $group/@title, "",
      string($group/@purpose), "",
      for $entry in $group/entry order by lower-case(local:label($entry))
      return "- [`" || local:label($entry) || "`](" || $route || $entry/@name || ") — " || $entry/@summary,
      ""
    ),
    "[XSD guide](/reference/xsd)", ""
  ), "&#10;")
};

declare function local:sidebar() as xs:string {
  serialize(array {
    map { "text": "XSD guide", "link": "/reference/xsd" },
    map { "text": "XSD reference", "link": $route },
    for $group in $catalog
    return map {
      "text": string($group/@title),
      "collapsed": true(),
      "items": array {
        for $entry in $group/entry order by lower-case(local:label($entry))
        return map { "text": local:label($entry), "link": $route || $entry/@name }
      }
    }
  }, map { "method": "json", "indent": true() }) || "&#10;"
};

(
  local:coverage(),
  file:write-text($destination || "/index.md", local:index()),
  file:write-text($destination || "/sidebar.json", local:sidebar()),
  for $entry in $catalog/entry
  return file:write-text($destination || "/" || $entry/@name || ".md",
                         local:page($entry, local:source($entry)))
)
