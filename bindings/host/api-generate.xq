xquery version "4.0";

(:
 : Lower bindings/host/api.xml (plus optional Clang c-api/1 JSON layout dumps)
 : into checked-in artifacts for every host binding:
 :
 :   --param=target=json        -> bindings/host/api.json
 :   --param=target=typescript  -> bindings/javascript/src/generated.ts
 :   --param=target=kotlin      -> bindings/kotlin/src/main/kotlin/dev/tinyactors/sxml/Generated.kt
 :   --param=target=swift       -> bindings/swift/Sources/Sxml/Generated.swift
 :
 : Run via:
 :   sxml xquery --context-item=bindings/host/api.xml \
 :     --param=target=<target> \
 :     [--param=host_described=/path/to/sxml_host.api.json] \
 :     [--param=js_described=/path/to/sxml_javascript.api.json] \
 :     bindings/host/api-generate.xq --method=text
 :)

declare namespace api = "https://www.tinyactors.dev/ns/sxml/api";
declare namespace local = "https://www.tinyactors.dev/ns/sxml/api/generate";

declare variable $target as xs:string external := "json";
declare variable $host_described as xs:string external := "";
declare variable $js_described as xs:string external := "";

declare variable $nl as xs:string := "&#10;";

declare function local:strip-prefix($name as xs:string, $prefix as xs:string) as xs:string {
  if (starts-with($name, $prefix)) then substring-after($name, $prefix) else $name
};

declare function local:camel-case($upper-snake as xs:string, $acronyms as xs:string*) as xs:string {
  let $parts := tokenize($upper-snake, "_")
  return string-join(
    for $part at $i in $parts
    return
      if ($i = 1) then
        lower-case($part)
      else if ($part = $acronyms) then
        $part
      else
        upper-case(substring($part, 1, 1)) || lower-case(substring($part, 2)),
    ""
  )
};

declare function local:ts-string($s as xs:string) as xs:string {
  "'" || replace(replace($s, "\\", "\\\\"), "'", "\\'") || "'"
};

declare function local:swift-string($s as xs:string) as xs:string {
  """" || replace(replace($s, "\\", "\\\\"), """", "\\""") || """"
};

declare function local:wasm32-layouts($path as xs:string) as map(*)? {
  if ($path = "") then ()
  else
    let $doc := json-doc($path)
    return map:merge(
      for $t in $doc?types?*
      where map:contains($t, "layout") and map:contains($t?layout, "wasm32")
      return map:entry(string($t?name), $t?layout?wasm32)
    )
};

declare function local:all-layouts($path as xs:string) as map(*)? {
  if ($path = "") then ()
  else
    let $doc := json-doc($path)
    return map:merge(
      for $t in $doc?types?*
      where map:contains($t, "layout")
      return map:entry(string($t?name), $t?layout)
    )
};

declare function local:emit-json($api as element(api:api)) as xs:string {
  let $constants := map:merge(
    for $c in $api/api:types/api:enum/api:constant
    return map:entry(string($c/@name), xs:integer($c/@value))
  )
  let $enums := map:merge(
    for $e in $api/api:types/api:enum
    return map:entry(string($e/@name), map:merge((
      map:entry("stripPrefix", string($e/@strip-prefix)),
      if ($e/@title) then map:entry("title", string($e/@title)) else (),
      if ($e/@note) then map:entry("note", string($e/@note)) else (),
      if ($e/@js-name) then map:entry("jsName", string($e/@js-name)) else (),
      if ($e/@kotlin-name) then map:entry("kotlinName", string($e/@kotlin-name)) else (),
      if ($e/@swift-name) then map:entry("swiftName", string($e/@swift-name)) else (),
      map:entry("values", array {
        for $c in $e/api:constant
        return map {
          "name": string($c/@name),
          "shortName": local:strip-prefix(string($c/@name), string($e/@strip-prefix)),
          "label": string(($c/@label, lower-case(replace(local:strip-prefix(string($c/@name), string($e/@strip-prefix)), "_", "-")))[1]),
          "value": xs:integer($c/@value),
          "summary": normalize-space(string($c))
        }
      })
    )))
  )
  let $objects := array {
    for $o in $api/api:objects/api:object
    return map:merge((
      map:entry("name", string($o/@name)),
      map:entry("type", string($o/@type)),
      map:entry("threading", string($o/@threading)),
      map:entry("phase", string($o/@phase)),
      if ($o/@js-name) then map:entry("jsName", string($o/@js-name)) else (),
      if ($o/@kotlin-name) then map:entry("kotlinName", string($o/@kotlin-name)) else (),
      if ($o/@swift-name) then map:entry("swiftName", string($o/@swift-name)) else (),
      if ($o/@subtitle) then map:entry("subtitle", string($o/@subtitle)) else (),
      map:entry("opens", array { tokenize(normalize-space(string($o/@opens)), " ")[. ne ""] }),
      map:entry("closes", string($o/@closes)),
      map:entry("outlivedBy", array { tokenize(normalize-space(string($o/@outlived-by)), " ")[. ne ""] }),
      map:entry("summary", normalize-space(string($o)))
    ))
  }
  let $operations := array {
    for $op in $api/api:operations/api:operation
    return map:merge((
      map:entry("name", string($op/@name)),
      map:entry("returns", string($op/@returns)),
      map:entry("tier", string($op/@tier)),
      map:entry("group", string($op/@group)),
      if ($op/@receiver) then map:entry("receiver", string($op/@receiver)) else (),
      map:entry("summary", normalize-space(string($op/api:summary))),
      map:entry("params", array {
        for $p in $op/api:param
        return map {
          "name": string($p/@name),
          "type": string($p/@type),
          "direction": string($p/@direction)
        }
      })
    ))
  }
  let $scenarios := array {
    for $sc in $api/api:scenarios/api:scenario
    let $step := ($sc/api:xpath, $sc/api:xquery, $sc/api:transform, $sc/api:validate, $sc/api:schematron, $sc/api:exi-roundtrip, $sc/api:bundle-run)[1]
    return map:merge((map {
      "id": string($sc/@id),
      "summary": normalize-space(string($sc/api:summary)),
      "features": array { tokenize(normalize-space(string($sc/@features)), " ")[. ne ""] },
      "documents": array {
        for $d in $sc/api:document
        return map {
          "uri": string($d/@uri),
          "text": string($d)
        }
      },
      "resources": array {
        for $r in $sc/api:resource
        return map:merge((
          map {
            "kind": string($r/@kind),
            "uri": string($r/@uri),
            "text": string($r)
          },
          if ($r/@chunk-byte-count) then map:entry("chunkByteCount", xs:integer($r/@chunk-byte-count)) else (),
          if ($r/@fail-after-chunks) then map:entry("failAfterChunks", xs:integer($r/@fail-after-chunks)) else ()
        ))
      },
      "step": map:merge((
        map:entry("kind", local-name($step)),
        map:entry("text", string($step)),
        if ($step/@base-uri) then map:entry("baseUri", string($step/@base-uri)) else (),
        if ($step/@mode) then map:entry("mode", string($step/@mode)) else (),
        if ($step/@alignment) then map:entry("alignment", string($step/@alignment)) else (),
        if ($step/@entrypoint-uri) then map:entry("entrypointUri", string($step/@entrypoint-uri)) else (),
        if ($step/@entrypoint-language) then map:entry("entrypointLanguage", string($step/@entrypoint-language)) else (),
        if ($step/@entry-uri) then map:entry("entryUri", string($step/@entry-uri)) else (),
        if ($step/@base-output-uri) then map:entry("baseOutputUri", string($step/@base-output-uri)) else (),
        if ($step/@streamed-source) then map:entry("streamedSource", string($step/@streamed-source)) else (),
        if ($step/api:entry) then map:entry("entries", array {
          for $ent in $step/api:entry
          return map {
            "path": string($ent/@path),
            "uri": string($ent/@uri),
            "kind": string($ent/@kind),
            "encoding": string(($ent/@encoding, "raw")[1]),
            "text": string($ent)
          }
        }) else ()
      )),
      "expect": map:merge((
        map:entry("status", string($sc/api:expect/@status)),
        if ($sc/api:expect/@code) then map:entry("code", string($sc/api:expect/@code)) else (),
        if ($sc/api:expect/@output) then map:entry("output", string($sc/api:expect/@output)) else (),
        if ($sc/api:expect/@validity) then map:entry("validity", string($sc/api:expect/@validity)) else (),
        if ($sc/api:expect/@valid) then map:entry("valid", xs:boolean($sc/api:expect/@valid)) else (),
        if ($sc/api:expect/@sink) then map:entry("sink", string($sc/api:expect/@sink)) else (),
        if ($sc/api:expect/@written-chunk-count) then map:entry("writtenChunkCount", xs:integer($sc/api:expect/@written-chunk-count)) else (),
        if ($sc/api:expect/@thrown) then map:entry("thrown", string($sc/api:expect/@thrown)) else (),
        if ($sc/api:result-document-sinks) then map:entry("resultDocuments", array {
          for $d in $sc/api:expect/api:result-document
          return map:merge((
            map { "uri": string($d/@uri), "sink": string($d/@sink) },
            if ($d/@output) then map:entry("output", string($d/@output)) else ()
          ))
        }) else ()
      ))
    },
    if ($sc/@output-chunk-byte-count) then map:entry("outputChunkByteCount", xs:integer($sc/@output-chunk-byte-count)) else (),
    if ($sc/api:result-document-sinks) then map:entry("resultDocumentSinks", true()) else (),
    if ($sc/api:expected-failure) then map:entry("expectedFailures", map:merge(
      for $f in $sc/api:expected-failure return map:entry(string($f/@binding), string($f/@reason))
    )) else (),
    if ($sc/api:sink) then map:entry("sink", map:merge((
      if ($sc/api:sink/@fail-at) then map:entry("failAt", xs:integer($sc/api:sink/@fail-at)) else ()
    ))) else ()
    ))
  }
  let $layouts := local:all-layouts($host_described)
  let $root := map:merge((
    map:entry("format", "sxml-host-api/1"),
    map:entry("summary", normalize-space(string($api/api:summary))),
    map:entry("constants", $constants),
    map:entry("enums", $enums),
    map:entry("objects", $objects),
    map:entry("operations", $operations),
    if (exists($layouts)) then map:entry("layouts", $layouts) else (),
    map:entry("scenarios", $scenarios)
  ))
  return serialize($root, map { "method": "json", "indent": true() }) || $nl
};

declare function local:emit-typescript($api as element(api:api)) as xs:string {
  let $host-wasm := local:wasm32-layouts($host_described)
  let $js-wasm := local:wasm32-layouts($js_described)
  let $enum := function($name as xs:string) as element(api:enum) { $api/api:types/api:enum[@name = $name] }
  let $union-type := function($e as element(api:enum), $ts-name as xs:string, $doc as xs:string, $exclude as xs:string*) as xs:string {
    "/** " || $doc || " */" || $nl ||
    "export type " || $ts-name || " =" || $nl ||
    string-join(
      for $c in $e/api:constant
      let $label := string($c/@label)
      where not($label = $exclude)
      return "  | " || local:ts-string($label),
      $nl
    ) || ";"
  }
  let $label-array := function($e as element(api:enum), $const-name as xs:string, $ts-type as xs:string, $exclude as xs:string*) as xs:string {
    "export const " || $const-name || ": readonly " || $ts-type || "[] = [" || $nl ||
    string-join(
      for $c in $e/api:constant
      let $label := string($c/@label)
      where not($label = $exclude)
      return "  " || local:ts-string($label) || ",",
      $nl
    ) || $nl || "];"
  }
  let $const-object := function($e as element(api:enum), $const-name as xs:string) as xs:string {
    let $prefix := string($e/@strip-prefix)
    return
      "export const " || $const-name || " = {" || $nl ||
      string-join(
        for $c in $e/api:constant
        let $short := local:strip-prefix(string($c/@name), $prefix)
        return "  " || $short || ": " || string($c/@value) || ",",
        $nl
      ) || $nl || "} as const;"
  }
  let $layout-entry := function($layouts as map(*)?, $struct-name as xs:string) as xs:string? {
    if (empty($layouts) or not(map:contains($layouts, $struct-name))) then ()
    else
      let $s := $layouts($struct-name)
      let $size := xs:integer($s?size)
      let $words := $size idiv 4
      let $fields :=
        if (map:contains($s, "offsets")) then
          string-join(
            for $fname in map:keys($s?offsets)
            order by xs:integer($s?offsets($fname)), $fname
            let $off := xs:integer($s?offsets($fname))
            return "      " || $fname || ": " || ($off idiv 4) || ",",
            $nl
          )
        else ""
      return
        "  " || $struct-name || ": {" || $nl ||
        "    bytes: " || $size || "," || $nl ||
        "    words: " || $words || "," || $nl ||
        "    fieldWords: {" || $nl ||
        $fields || $nl ||
        "    }," || $nl ||
        "  },"
  }
  let $wasm-structs := (
    "sxml_host_error",
    "sxml_host_side_result",
    "sxml_host_side_result_list",
    "sxml_host_validate_request",
    "sxml_host_transform_request",
    "sxml_host_query_evaluate_request",
    "sxml_host_exi_encode_request",
    "sxml_host_exi_parse_request",
    "sxml_host_schematron_description",
    "sxml_host_program_info",
    "sxml_host_disassemble_request",
    "sxml_host_expression_description",
    "sxml_host_bundle_open_options",
    "sxml_host_bundle_info",
    "sxml_host_bundle_entry_info",
    "sxml_host_bundle_write_entry",
    "sxml_host_bundle_write_request",
    "sxml_host_bundle_run_request"
  )
  let $layout-lines := (
    for $n in $wasm-structs return $layout-entry($host-wasm, $n),
    $layout-entry($js-wasm, "sxml_javascript_processor_request")
  )
  return string-join((
    "// Generated from bindings/host/api.xml by bindings/host/api-generate.xq.",
    "// Do not edit by hand; regenerate via bindings/host/check-api.mjs --update.",
    "",
    $union-type($enum("sxml_resource_kind"), "ResourceKind", "What a resolver is asked for (sxml_resource_kind).", ()),
    "",
    $label-array($enum("sxml_resource_kind"), "RESOURCE_KINDS", "ResourceKind", ()),
    "",
    $union-type($enum("sxml_validity"), "Validity", "The validity of a schema validation root (sxml_validity).", ()),
    "",
    $label-array($enum("sxml_validity"), "VALIDITIES", "Validity", ()),
    "",
    $union-type($enum("sxml_validation_mode"), "ValidationMode", "How a schema validation root is assessed (sxml_validation_mode).", ()),
    "",
    $union-type($enum("sxml_xslt_result_delivery"), "ResultDelivery", "How an XSLT transformation result is delivered (sxml_xslt_result_delivery).", ("default")),
    "",
    "export const RESULT_DELIVERIES: Readonly<Record<ResultDelivery, number>> = {",
    string-join(
      for $c in $enum("sxml_xslt_result_delivery")/api:constant
      let $label := string($c/@label)
      where $label ne "default"
      return "  " || local:ts-string($label) || ": " || string($c/@value) || ",",
      $nl
    ),
    "};",
    "",
    $union-type($enum("sxml_exi_alignment"), "ExiAlignment", "How EXI events and values are laid out (sxml_exi_alignment).", ()),
    "",
    $label-array($enum("sxml_exi_alignment"), "EXI_ALIGNMENTS", "ExiAlignment", ()),
    "",
    $union-type($enum("sxml_source_location_policy"), "SourceLocationPolicy", "Whether parsed nodes retain line and column numbers (sxml_source_location_policy).", ()),
    "",
    $label-array($enum("sxml_source_location_policy"), "SOURCE_LOCATION_POLICIES", "SourceLocationPolicy", ()),
    "",
    $union-type($enum("sxml_program_language"), "ProgramLanguage", "Language stored in a precompiled .sxmlc container (sxml_program_language).", ()),
    "",
    $label-array($enum("sxml_program_language"), "PROGRAM_LANGUAGES", "ProgramLanguage", ()),
    "",
    $union-type($enum("sxml_program_code_format"), "ProgramCodeFormat", "Executable code format stored in a .sxmlc container (sxml_program_code_format).", ()),
    "",
    $label-array($enum("sxml_program_code_format"), "PROGRAM_CODE_FORMATS", "ProgramCodeFormat", ()),
    "",
    $union-type($enum("sxml_program_disassembly_format"), "ProgramDisassemblyFormat", "Output format of bytecode disassembly (sxml_program_disassembly_format).", ()),
    "",
    $label-array($enum("sxml_program_disassembly_format"), "PROGRAM_DISASSEMBLY_FORMATS", "ProgramDisassemblyFormat", ()),
    "",
    $union-type($enum("sxml_bundle_entry_kind"), "BundleEntryKind", "Logical role of a bundle entry (sxml_bundle_entry_kind).", ()),
    "",
    $label-array($enum("sxml_bundle_entry_kind"), "BUNDLE_ENTRY_KINDS", "BundleEntryKind", ()),
    "",
    $union-type($enum("sxml_bundle_entry_encoding"), "BundleEntryEncoding", "Payload encoding of a bundle entry (sxml_bundle_entry_encoding).", ()),
    "",
    $label-array($enum("sxml_bundle_entry_encoding"), "BUNDLE_ENTRY_ENCODINGS", "BundleEntryEncoding", ()),
    "",
    $union-type($enum("sxml_bundle_compression"), "BundleCompression", "Outer archive compression when writing a bundle (sxml_bundle_compression).", ()),
    "",
    $label-array($enum("sxml_bundle_compression"), "BUNDLE_COMPRESSIONS", "BundleCompression", ()),
    "",
    $const-object($enum("sxml_status"), "SXML_STATUS"),
    "",
    $const-object($enum("sxml_resource_form"), "SXML_RESOURCE_FORM"),
    "",
    $const-object($enum("sxml_xslt_invocation_kind"), "SXML_XSLT_INVOCATION_KIND"),
    "",
    $const-object($enum("sxml_host_output_event_kind"), "SXML_HOST_OUTPUT_EVENT_KIND"),
    "",
    $const-object($enum("sxml_host_side_result_kind"), "SXML_HOST_SIDE_RESULT_KIND"),
    "",
    "export const WASM32_LAYOUT = {",
    $layout-lines,
    "} as const;",
    ""
  ), $nl)
};

declare function local:emit-kotlin($api as element(api:api)) as xs:string {
  let $enum := function($name as xs:string) as element(api:enum) { $api/api:types/api:enum[@name = $name] }
  let $kt-enum := function($e as element(api:enum), $kt-name as xs:string, $fallback as xs:string?) as xs:string {
    let $prefix := string($e/@strip-prefix)
    let $entries := string-join(
      for $c in $e/api:constant
      let $doc := replace(normalize-space(string($c)), "\*/", "* /")
      let $doc-line := if ($doc ne "") then "    /** " || $doc || " */" || $nl else ""
      return $doc-line || "    " || local:strip-prefix(string($c/@name), $prefix) || ",",
      $nl
    )
    return
      "enum class " || $kt-name || " {" || $nl ||
      $entries || $nl ||
      (if (exists($fallback)) then
        "    ;" || $nl || $nl ||
        "    internal companion object {" || $nl ||
        "        fun of(number: Int): " || $kt-name || " = entries.getOrElse(number) { " || $fallback || " }" || $nl ||
        "    }" || $nl
      else "") ||
      "}"
  }
  let $delivery := $enum("sxml_xslt_result_delivery")
  let $delivery-entries := string-join(
    for $name in ("SXML_XSLT_RESULT_DELIVERY_SERIALIZED", "SXML_XSLT_RESULT_DELIVERY_RAW", "SXML_XSLT_RESULT_DELIVERY_TREE")
    let $c := $delivery/api:constant[@name = $name]
    let $doc := replace(normalize-space(string($c)), "\*/", "* /")
    let $doc-line := if ($doc ne "") then "    /** " || $doc || " */" || $nl else ""
    return $doc-line || "    " || local:strip-prefix($name, string($delivery/@strip-prefix)) || "(" || string($c/@value) || "),",
    $nl
  )
  let $side := $enum("sxml_host_side_result_kind")
  let $side-consts := string-join(
    for $c in $side/api:constant
    return "    const val " || local:strip-prefix(string($c/@name), string($side/@strip-prefix)) || " = " || string($c/@value),
    $nl
  )
  return string-join((
    "// Generated from bindings/host/api.xml by bindings/host/api-generate.xq.",
    "// Do not edit by hand; regenerate via bindings/host/check-api.mjs --update.",
    "package dev.tinyactors.sxml",
    "",
    "/** The status of a failed call: the names of `sxml_status` in order. */",
    $kt-enum($enum("sxml_status"), "Status", "INVALID_ARGUMENT"),
    "",
    "/** What a resource request is for: `sxml_resource_kind` in order. */",
    $kt-enum($enum("sxml_resource_kind"), "ResourceKind", "XML_DOCUMENT"),
    "",
    "/** How the validation root is assessed: `sxml_validation_mode` in order. */",
    $kt-enum($enum("sxml_validation_mode"), "ValidationMode", ()),
    "",
    "/** The validity of the validation root: `sxml_validity` in order. */",
    $kt-enum($enum("sxml_validity"), "Validity", "INVALID"),
    "",
    "/** How an XSLT result reaches you: `sxml_xslt_result_delivery` values. */",
    "enum class ResultDelivery(internal val number: Int) {",
    $delivery-entries,
    "}",
    "",
    "/** How EXI events and values are laid out: `sxml_exi_alignment` in order. */",
    $kt-enum($enum("sxml_exi_alignment"), "ExiAlignment", ()),
    "",
    "/** Whether parsed nodes retain line and column numbers: `sxml_source_location_policy` in order. */",
    $kt-enum($enum("sxml_source_location_policy"), "SourceLocationPolicy", ()),
    "",
    "/** Language stored in a precompiled .sxmlc container: `sxml_program_language` in order. */",
    $kt-enum($enum("sxml_program_language"), "ProgramLanguage", "NONE"),
    "",
    "/** Executable code format in a .sxmlc container: `sxml_program_code_format` in order. */",
    $kt-enum($enum("sxml_program_code_format"), "ProgramCodeFormat", "NONE"),
    "",
    "/** Output format of bytecode disassembly: `sxml_program_disassembly_format` in order. */",
    $kt-enum($enum("sxml_program_disassembly_format"), "ProgramDisassemblyFormat", ()),
    "",
    "/** Logical role of a bundle entry: `sxml_bundle_entry_kind` in order. */",
    $kt-enum($enum("sxml_bundle_entry_kind"), "BundleEntryKind", "NONE"),
    "",
    "/** Payload encoding of a bundle entry: `sxml_bundle_entry_encoding` in order. */",
    $kt-enum($enum("sxml_bundle_entry_encoding"), "BundleEntryEncoding", ()),
    "",
    "/** Outer archive compression when writing a bundle: `sxml_bundle_compression` in order. */",
    $kt-enum($enum("sxml_bundle_compression"), "BundleCompression", ()),
    "",
    "/** Values of `sxml_host_side_result_kind`. */",
    "internal object SideResultKind {",
    $side-consts,
    "}",
    ""
  ), $nl)
};

declare function local:emit-swift($api as element(api:api)) as xs:string {
  let $enum := function($name as xs:string) as element(api:enum) { $api/api:types/api:enum[@name = $name] }
  let $swift-doc := function($c as element(api:constant)) as xs:string {
    let $doc := normalize-space(string($c))
    return if ($doc ne "") then "    /// " || $doc || $nl else ""
  }
  let $status := $enum("sxml_status")
  let $status-cases := string-join(
    for $c in $status/api:constant
    let $short := local:strip-prefix(string($c/@name), string($status/@strip-prefix))
    let $case-name := local:camel-case($short, ("UTF8"))
    return $swift-doc($c) || "    case " || $case-name || " = " || local:swift-string($short),
    $nl
  )
  let $rk := $enum("sxml_resource_kind")
  let $rk-cases := string-join(
    for $c in $rk/api:constant
    let $short := local:strip-prefix(string($c/@name), string($rk/@strip-prefix))
    let $case-name := local:camel-case($short, ())
    return $swift-doc($c) || "    case " || $case-name || " = " || local:swift-string(string($c/@label)),
    $nl
  )
  let $vm := $enum("sxml_validation_mode")
  let $vm-cases := string-join(
    for $c in $vm/api:constant
    let $short := local:strip-prefix(string($c/@name), string($vm/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || string($c/@value),
    $nl
  )
  let $val := $enum("sxml_validity")
  let $val-cases := string-join(
    for $c in $val/api:constant
    let $short := local:strip-prefix(string($c/@name), string($val/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || local:swift-string(string($c/@label)),
    $nl
  )
  let $del := $enum("sxml_xslt_result_delivery")
  let $del-cases := string-join(
    for $c in $del/api:constant
    let $short := local:strip-prefix(string($c/@name), string($del/@strip-prefix))
    where $short ne "DEFAULT"
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || string($c/@value),
    $nl
  )
  let $exi := $enum("sxml_exi_alignment")
  let $exi-cases := string-join(
    for $c in $exi/api:constant
    let $short := local:strip-prefix(string($c/@name), string($exi/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || string($c/@value),
    $nl
  )
  let $pl := $enum("sxml_program_language")
  let $pl-cases := string-join(
    for $c in $pl/api:constant
    let $short := local:strip-prefix(string($c/@name), string($pl/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || local:swift-string(string($c/@label)),
    $nl
  )
  let $pcf := $enum("sxml_program_code_format")
  let $pcf-cases := string-join(
    for $c in $pcf/api:constant
    let $short := local:strip-prefix(string($c/@name), string($pcf/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || local:swift-string(string($c/@label)),
    $nl
  )
  let $pdf := $enum("sxml_program_disassembly_format")
  let $pdf-cases := string-join(
    for $c in $pdf/api:constant
    let $short := local:strip-prefix(string($c/@name), string($pdf/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || string($c/@value),
    $nl
  )
  let $bek := $enum("sxml_bundle_entry_kind")
  let $bek-cases := string-join(
    for $c in $bek/api:constant
    let $short := local:strip-prefix(string($c/@name), string($bek/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || local:swift-string(string($c/@label)),
    $nl
  )
  let $bee := $enum("sxml_bundle_entry_encoding")
  let $bee-cases := string-join(
    for $c in $bee/api:constant
    let $short := local:strip-prefix(string($c/@name), string($bee/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || local:swift-string(string($c/@label)),
    $nl
  )
  let $bc := $enum("sxml_bundle_compression")
  let $bc-cases := string-join(
    for $c in $bc/api:constant
    let $short := local:strip-prefix(string($c/@name), string($bc/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || string($c/@value),
    $nl
  )
  let $loc := $enum("sxml_source_location_policy")
  let $loc-cases := string-join(
    for $c in $loc/api:constant
    let $short := local:strip-prefix(string($c/@name), string($loc/@strip-prefix))
    return $swift-doc($c) || "    case " || local:camel-case($short, ()) || " = " || string($c/@value),
    $nl
  )
  return string-join((
    "// Generated from bindings/host/api.xml by bindings/host/api-generate.xq.",
    "// Do not edit by hand; regenerate via bindings/host/check-api.mjs --update.",
    "",
    "/// The status of a failure (include/sxml/status.h), by the names of",
    "/// `sxml_status` without the `SXML_STATUS_` prefix.",
    "public enum Status: String, Sendable, CaseIterable {",
    $status-cases,
    "    /// A name this package does not know (the set is closed; it cannot",
    "    /// happen unless the library is newer than the package).",
    "    case unknown = ""UNKNOWN""",
    "",
    "    /// The name as `sxml_status_name` gives it without its prefix, such",
    "    /// as ""DYNAMIC_ERROR"".",
    "    public var name: String { rawValue }",
    "}",
    "",
    "/// What a resolver is asked for, by the JavaScript package's names, in",
    "/// the order of `sxml_resource_kind`.",
    "public enum ResourceKind: String, Sendable, CaseIterable {",
    $rk-cases,
    "}",
    "",
    "/// How the validation root is validated (XSD 1.1 Part 1, 5.2), by the",
    "/// values of `sxml_validation_mode`.",
    "public enum ValidationMode: UInt32, Sendable, CaseIterable {",
    $vm-cases,
    "}",
    "",
    "/// The validity of the validation root (Part 1, 3.3.5.1), by the names of",
    "/// the JavaScript package.",
    "public enum Validity: String, Sendable, CaseIterable {",
    $val-cases,
    "}",
    "",
    "/// How a result reaches you (XSLT 4.0, 2.4.6), by the values of",
    "/// `sxml_xslt_result_delivery`.",
    "public enum ResultDelivery: UInt32, Sendable, CaseIterable {",
    $del-cases,
    "}",
    "",
    "/// How EXI events and values are laid out (EXI 1.0, 5.4), by the",
    "/// values of `sxml_exi_alignment`.",
    "public enum ExiAlignment: UInt32, Sendable, CaseIterable {",
    $exi-cases,
    "}",
    "",
    "/// Whether parsed nodes retain line and column numbers, by the values",
    "/// of `sxml_source_location_policy`.",
    "public enum SourceLocationPolicy: UInt32, Sendable, CaseIterable {",
    $loc-cases,
    "}",
    "",
    "/// Language stored in a precompiled .sxmlc container (`sxml_program_language`).",
    "public enum ProgramLanguage: String, Sendable, CaseIterable {",
    $pl-cases,
    "}",
    "",
    "/// Executable code format in a .sxmlc container (`sxml_program_code_format`).",
    "public enum ProgramCodeFormat: String, Sendable, CaseIterable {",
    $pcf-cases,
    "}",
    "",
    "/// Output format of bytecode disassembly, by the values of `sxml_program_disassembly_format`.",
    "public enum ProgramDisassemblyFormat: UInt32, Sendable, CaseIterable {",
    $pdf-cases,
    "}",
    "",
    "/// Logical role of a bundle entry (`sxml_bundle_entry_kind`).",
    "public enum BundleEntryKind: String, Sendable, CaseIterable {",
    $bek-cases,
    "}",
    "",
    "/// Payload encoding of a bundle entry (`sxml_bundle_entry_encoding`).",
    "public enum BundleEntryEncoding: String, Sendable, CaseIterable {",
    $bee-cases,
    "}",
    "",
    "/// Outer archive compression when writing a bundle (`sxml_bundle_compression`).",
    "public enum BundleCompression: UInt32, Sendable, CaseIterable {",
    $bc-cases,
    "}",
    ""
  ), $nl)
};

let $api := /api:api
return
  switch ($target)
    case "json" return local:emit-json($api)
    case "typescript" return local:emit-typescript($api)
    case "kotlin" return local:emit-kotlin($api)
    case "swift" return local:emit-swift($api)
    default return error(xs:QName("local:unknown-target"), "unknown api-generate target: " || $target)






