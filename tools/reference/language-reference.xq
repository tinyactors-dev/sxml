declare namespace file = "http://expath.org/ns/file";
declare namespace e = "http://www.w3.org/1999/XSL/Spec/ElementSyntax";
declare option output:method "text";

declare variable $root as xs:string external;
declare variable $out as xs:string external;

declare variable $xpath := doc($root || "/tools/reference/xpath-syntax.xml")/reference/group;
declare variable $xslt := (
  doc($root || "/tools/reference/xslt-syntax.xml")/reference/group,
  doc($root || "/tools/reference/xslt-language.xml")/reference/group
);
declare variable $catalog := doc($root || "/third_party/qtspecs/xslt-40-element-catalog.xml")
  /e:instructions/e:element-syntax;
declare variable $grammar := parse-json(file:read-text($root || "/grammars/xpath/src/grammar.json"))?rules;
declare variable $icons := file:read-text($root || "/website/reference/examples/icons.svg");
declare variable $svg-namespace := "http://www.w3.org/2000/svg";
declare variable $xpath-draft := "https://qt4cg.org/specifications/xquery-40/xpath-40.html";
declare variable $xslt-draft := "https://qt4cg.org/specifications/xslt-40/Overview.html";

declare function local:grammar-fields($node as map(*), $field as xs:string) as map(*)* {
  if ($node?type = "FIELD" and $node?name = $field) then $node?content
  else (
    $node?content[. instance of map(*)] ! local:grammar-fields(., $field),
    $node?members?* ! local:grammar-fields(., $field)
  )
};

declare function local:terminals($node as map(*)) as xs:string* {
  if ($node?type = "STRING") then $node?value
  else $node?members?* ! local:terminals(.)
};

declare function local:coverage() as empty-sequence() {
  let $missing-operators := distinct-values($grammar?* ! local:grammar-fields(., "operator") ! local:terminals(.))
    [not(. = tokenize(string-join($xpath/entry/row/@syntax, " "), "[\s,]+"))]
  let $axes := local:grammar-fields($grammar?axis, "name") ! local:terminals(.) ! (. || "::")
  let $actual-axes := $xpath/entry[@id = "axes"]/row/@syntax ! string()
  let $actual-elements := $xslt/entry[not(@anchor)]/@id ! string()
  let $expected-elements := $catalog/@name ! string()
  return
    if (exists($missing-operators))
    then error((), "Missing XPath operators: " || string-join($missing-operators, ", "))
    else if (not(deep-equal(sort($axes), sort($actual-axes))))
    then error((), "XPath axis inventory differs from the grammar.")
    else if (not(deep-equal(sort($expected-elements), sort($actual-elements))))
    then error((), "XSLT element inventory differs from the catalog. Missing: " ||
      string-join($expected-elements[not(. = $actual-elements)], ", ") || ". Extra: " ||
      string-join($actual-elements[not(. = $expected-elements)], ", "))
    else ()
};

declare function local:title($entry as element(entry)) as xs:string {
  string(($entry/@title, "xsl:" || $entry/@id)[1])
};

declare function local:language($lang as xs:string) as xs:string {
  if ($lang = "xpath") then "XPath" else "XSLT"
};

declare function local:code($text as xs:string) as xs:string {
  let $cell := replace($text, "\|", "\\|")
  return
    if (contains($text, "{{")) then
      "<code v-pre>" ||
        replace(replace(replace($cell, "&amp;", "&amp;amp;"), "<", "&amp;lt;"), ">", "&amp;gt;") ||
      "</code>"
    else if (contains($text, "`")) then "`` " || $cell || " ``"
    else "`" || $cell || "`"
};

declare function local:content-model($node as element()) as xs:string {
  let $body :=
    typeswitch ($node)
      case element(e:sequence) return "(" || string-join($node/* ! local:content-model(.), ", ") || ")"
      case element(e:choice) return "(" || string-join($node/* ! local:content-model(.), " | ") || ")"
      case element(e:element) return "xsl:" || $node/@name
      case element(e:model) return string($node/@name)
      case element(e:text) return "text"
      case element(e:empty) return "empty"
      default return normalize-space($node)
  return $body || (
    switch (string($node/@repeat))
      case "zero-or-one" return "?"
      case "zero-or-more" return "*"
      case "one-or-more" return "+"
      default return ""
  )
};

declare function local:attribute-value($node as element()) as xs:string {
  typeswitch ($node)
    case element(e:data-type) return string($node/@name)
    case element(e:constant) return string($node/@value)
    case element(e:attribute-value-template) return "AVT of " ||
      string-join($node/* ! local:attribute-value(.), " | ")
    default return string-join($node/* ! local:attribute-value(.), " | ")
};

declare function local:attributes($syntax as element(e:element-syntax)) as xs:string* {
  let $rows :=
    for $attribute in $syntax/e:attribute
    let $value := string-join($attribute/* ! local:attribute-value(.), " | ")
    return "| " || local:code(string($attribute/@name)) ||
      " | " || (if ($value ne "") then local:code($value) else "—") || " | " ||
      (if ($attribute/@required = "yes") then "Yes" else "—") || " | " ||
      (if ($attribute/@default) then local:code(string($attribute/@default)) else "—") || " |"
  return ("## Attributes", "",
    if (exists($rows)) then (
      "| Name | Value | Required | Default |", "| --- | --- | --- | --- |", $rows
    ) else "The element has no element-specific attributes in the catalog.", "",
    "See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.", "")
};

declare function local:element-details($syntax as element(e:element-syntax)) as xs:string* {
  let $children := $syntax/*[self::e:sequence or self::e:choice or self::e:element or self::e:model or self::e:empty or self::e:text]
  let $parents := $syntax/e:allowed-parents/*
  return (
    local:attributes($syntax),
    if (exists($parents)) then (
      "## Where it can appear", "",
      string-join(for $parent in $parents
        let $name := string($parent/@name)
        return if ($parent/self::e:parent and $name = $catalog/@name) then
          "[`xsl:" || $name || "`](/reference/xslt-reference/" || $name || ")"
        else replace($name, "-", " "), ", "),
      ""
    ) else (),
    if (exists($children)) then (
      "## Child content", "", "```text",
      string-join($children ! local:content-model(.), ", "),
      "```", "",
      "In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.", ""
    ) else ()
  )
};

declare function local:stylesheet($lab as element(lab)) as xs:string {
  string-join((
    '<xsl:stylesheet version="4.0"',
    '  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"',
    '  xmlns:xs="http://www.w3.org/2001/XMLSchema"',
    '  xmlns:f="urn:reference:examples"',
    '  xmlns:svg="' || $svg-namespace || '" exclude-result-prefixes="xs f svg">',
    '  <xsl:output method="' || ($lab/@method, "text")[1] || '" omit-xml-declaration="yes"/>',
    if ($lab/@top = "yes") then replace(string($lab), "^&#10;|&#10;$", "")
    else ("  <xsl:template match=""/"">", replace(string($lab), "^&#10;|&#10;$", ""),
          "  </xsl:template>"),
    '</xsl:stylesheet>'
  ), "&#10;")
};

declare function local:exercise($lab as element(lab), $lang as xs:string) as map(*) {
  map:merge((
    map { "engine": $lang, "program":
      if ($lang = "xslt") then local:stylesheet($lab)
      else if ($lab/@context = "icons") then
        'declare namespace svg = "' || $svg-namespace || '";&#10;' || string($lab)
      else string($lab)
    },
    if ($lang = "xslt" or $lab/@context = "icons") then map { "inputXml": $icons } else (),
    if ($lang = "xpath") then map { "method": string(($lab/@method, "text")[1]) } else ()
  ))
};

declare function local:related-lab($entry as element(entry)) as element(entry)? {
  let $tag := "<xsl:" || $entry/@id || "[\s/>]"
  return ($xslt/entry[lab[matches(., $tag)]])[1]
};

declare function local:page($entry as element(entry), $lang as xs:string) as xs:string {
  let $title := local:title($entry)
  let $element := if ($lang = "xslt" and not($entry/@anchor))
    then exactly-one($catalog[@name = $entry/@id]) else ()
  let $lab := $entry/lab
  let $related := if ($element and not($lab)) then local:related-lab($entry) else ()
  let $draft := if ($lang = "xpath") then $xpath-draft else $xslt-draft
  let $anchor := string(($entry/@anchor, "element-" || $entry/@id)[1])
  return string-join((
    "---", "title: " || serialize($title, map { "method": "json" }), "---", "",
    if ($lab) then (
      "<script setup>",
      if ($lab/@preview = "icons") then
        "import IconExercisePreview from '../../.vitepress/theme/IconExercisePreview.vue'" else (),
      "const example = " || serialize(local:exercise($lab, $lang), map { "method": "json" }),
      "</script>", ""
    ) else (),
    if ($related) then (
      "[See it in the " || local:code(local:title($related)) ||
        " example](/reference/xslt-reference/" || $related/@id || "#try-it).", ""
    ) else (),
    "# " || $title, "",
    string($entry/@summary), "",
    if ($entry/row) then (
      "## Syntax", "", "| Syntax | Behavior |", "| --- | --- |",
      for $row in $entry/row return
        "| " || local:code(string($row/@syntax)) || " | " || replace($row/@meaning, "\|", "\\|") || " |",
      ""
    ) else (),
    if ($lab) then (
      "## Try it", "",
      if ($lab/@preview = "icons") then (
        '<BookExercise :config="example" expanded>',
        '  <template #preview="{ source, output }">',
        '    <IconExercisePreview :source="source" :output="output" />',
        '  </template>',
        '</BookExercise>'
      ) else '<BookExercise :config="example" expanded />',
      "",
      "::: details Expected result", "", "```text",
      string($lab/@expect), "```", "", ":::", ""
    ) else (),
    if ($element) then local:element-details($element) else (),
    if ($entry/@id = "calls") then ("[Browse functions by name](/reference/#all-functions).", "") else (),
    "[Section in the " || local:language($lang) || " 4.0 draft](" || $draft || "#" || $anchor || ")", "",
    "[Back to the " || local:language($lang) || " language reference](/reference/" || $lang || "-reference/)", ""
  ), "&#10;")
};

declare function local:index($groups as element(group)*, $lang as xs:string) as xs:string {
  let $title := local:language($lang) || " language reference"
  return string-join((
    "---", "title: " || $title, "---", "",
    "# " || $title, "",
    if ($lang = "xpath") then
      "Look up XPath operators, axes, node tests, and expression forms. Each topic includes syntax, behavior, and an editable example."
    else "Look up every element in the XSLT 4.0 catalog shipped with sxml, plus patterns, value templates, and standard attributes. The reference gives each element’s purpose and catalog syntax. Pages with a runnable example use the browser’s sxml runtime.", "",
    "- [" || local:language($lang) || " guide](/reference/" || $lang || ")",
    "- [Function reference](/reference/#all-functions)",
    if ($lang = "xslt") then "- [XPath language reference](/reference/xpath-reference/)" else (), "",
    for $group in $groups
    return (
      "## " || $group/@title, "",
      for $entry in $group/entry
      return "- [" || (if ($entry/@title) then local:title($entry) else local:code(local:title($entry))) ||
        "](/reference/" || $lang || "-reference/" || $entry/@id || ") — " || $entry/@summary,
      ""
    )
  ), "&#10;")
};

declare function local:sidebar($groups as element(group)*, $lang as xs:string) as xs:string {
  let $url := "/reference/" || $lang
  return serialize(array {
    map { "text": local:language($lang) || " guide", "link": $url },
    map { "text": local:language($lang) || " language reference", "link": $url || "-reference/" },
    for $group in $groups return map {
      "text": string($group/@title), "collapsed": $lang = "xslt",
      "items": array {
        for $entry in $group/entry return map {
          "text": local:title($entry), "link": $url || "-reference/" || $entry/@id
        }
      }
    }
  }, map { "method": "json", "indent": true() }) || "&#10;"
};

local:coverage(),
for $lang in ("xpath", "xslt")
let $base := $out || "/" || $lang || "-reference/"
let $groups := if ($lang = "xpath") then $xpath else $xslt
return (
  file:write-text($base || "index.md", local:index($groups, $lang)),
  file:write-text($base || "sidebar.json", local:sidebar($groups, $lang)),
  for $entry in $groups/entry
  return file:write-text($base || $entry/@id || ".md", local:page($entry, $lang))
)
