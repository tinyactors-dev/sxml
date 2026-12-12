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
      "header": string(($e/@header, "bindings/host/sxml_host.h")[1]),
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
  "records": array {
    for $r in /api:api/api:types/api:record
    return map {
      "name": string($r/@name),
      "summary": normalize-space(string($r/api:summary)),
      "fields": array {
        for $f in $r/api:field
        return map {
          "name": string($f/@name),
          "type": string($f/@type),
          "summary": normalize-space(string($f))
        }
      }
    }
  },
  "operations": array {
    for $op in /api:api/api:operations/api:operation
    return map {
      "name": string($op/@name),
      "returns": string($op/@returns),
      "tier": string($op/@tier),
      "group": string($op/@group),
      "receiver": string($op/@receiver),
      "summary": normalize-space(string($op/api:summary)),
      "details": array { $op/api:details/* ! normalize-space(string(.)) },
      "params": array {
        for $p in $op/api:param
        return map {
          "name": string($p/@name),
          "type": string($p/@type),
          "direction": string($p/@direction),
          "summary": normalize-space(string($p))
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
