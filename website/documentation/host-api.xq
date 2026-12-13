declare namespace api = "https://www.tinyactors.dev/ns/sxml/api";

map {
  "summary": normalize-space(string(/api:api/api:summary)),
  "objects": array {
    for $o in /api:api/api:objects/api:object
    return map {
      "name": string($o/@name),
      "type": string($o/@type),
      "threading": string($o/@threading),
      "phase": string($o/@phase),
      "jsName": string($o/@js-name),
      "kotlinName": string($o/@kotlin-name),
      "swiftName": string($o/@swift-name),
      "subtitle": string($o/@subtitle),
      "opens": array { tokenize(normalize-space(string($o/@opens)), '\s+')[. ne ''] },
      "closes": string($o/@closes),
      "outlivedBy": array { tokenize(normalize-space(string($o/@outlived-by)), '\s+')[. ne ''] },
      "summary": normalize-space(string($o))
    }
  },
  "enums": array {
    for $e in /api:api/api:types/api:enum
    return map {
      "name": string($e/@name),
      "header": string($e/@header),
      "stripPrefix": string($e/@strip-prefix),
      "title": string($e/@title),
      "note": string($e/@note),
      "jsName": string($e/@js-name),
      "kotlinName": string($e/@kotlin-name),
      "swiftName": string($e/@swift-name),
      "values": array {
        for $c in $e/api:constant
        return map {
          "name": string($c/@name),
          "shortName": if (starts-with(string($c/@name), string($e/@strip-prefix)))
                       then substring-after(string($c/@name), string($e/@strip-prefix))
                       else string($c/@name),
          "label": string($c/@label),
          "value": xs:integer($c/@value),
          "summary": normalize-space(string($c))
        }
      }
    }
  },
  "operations": array {
    (: Every core function, by the object it acts on; build.mjs adds each
       one's contract from the C reference. :)
    for $f in /api:api/api:core/api:function
    return map {
      "name": string($f/@name),
      "returns": string($f/@returns),
      "group": string($f/@group),
      "receiver": string($f/@object),
      "params": array {
        for $p in $f/api:param
        return map {
          "name": string($p/@name),
          "type": string($p/@c-type),
          "direction": if ($p/@crossing = "out") then "out" else "in"
        }
      }
    }
  },
  "scenarios": array {
    for $sc in /api:api/api:scenarios/api:scenario
    let $step := ($sc/api:xpath, $sc/api:xquery, $sc/api:transform, $sc/api:validate, $sc/api:schematron, $sc/api:exi-roundtrip, $sc/api:bundle-run)[1]
    return map {
      "id": string($sc/@id),
      "summary": normalize-space(string($sc/api:summary)),
      "features": array { tokenize(normalize-space(string($sc/@features)), '\s+')[. ne ''] },
      "stepKind": local-name($step),
      "status": string($sc/api:expect/@status),
      "code": string($sc/api:expect/@code),
      "output": string($sc/api:expect/@output),
      "validity": string($sc/api:expect/@validity),
      "valid": string($sc/api:expect/@valid)
    }
  }
}
