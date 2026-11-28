---
title: fn:load-xquery-module
outline: [2, 3]
---

# fn:load-xquery-module

<span class="ref-badge ref-complete">Complete</span>

Compiles an XQuery library module at run time, from a string or a file, and returns its public functions and global variables as maps keyed by QName, ready to call.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Dynamic evaluation](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-load-xquery-module)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:load-xquery-module($module-uri as xs:string, $options as map(*)? := {}) as fn:load-xquery-module-record
```

## When to use it

Use it for plug-ins and rules that are not known when the main query is written: business rules kept in a database, a module chosen by configuration, or code generated on the fly. When the module is fixed, a static `import module` is simpler and catches errors earlier.

The result has two entries: `functions`, a map from each function's QName to a map from arity to function item, and `variables`, a map from each variable's QName to its value. `variables` in the options supplies external variables.

## Examples

### A module from a string, with an external variable

```xquery
let $module := load-xquery-module("urn:tax", {
  "content": 'module namespace t = "urn:tax";
              declare variable $t:rate external := 0.2;
              declare function t:gross($net) { $net * (1 + $t:rate) };',
  "variables": { QName("urn:tax", "rate"): 0.1 }
})
return $module?functions?(QName("urn:tax", "gross"))?1(100)
```

sxml prints:

```text
110
```

### A module from a file

```xquery
file:write-text("rules.xqm", 'module namespace r = "urn:rules"; declare function r:limit() { 42 };'),
load-xquery-module("urn:rules", { "location-hints": "rules.xqm" })?functions?(QName("urn:rules", "limit"))?0()
```

sxml prints:

```text
42
```

### One function item per arity

```xquery
let $module := load-xquery-module("urn:a", {
  "content": 'module namespace a = "urn:a"; declare function a:add($x, $y := 1) { $x + $y };'
})
return map:keys($module?functions?(QName("urn:a", "add")))
```

sxml prints:

```text
1
2
```

### A static error in the module

```xquery
load-xquery-module("urn:a", { "content": 'module namespace a = "urn:a"; declare function a:f() { $undeclared };' })
```

raises `err:FOQM0003`.

## Notes

- The namespace you ask for must be the module's target namespace: otherwise the call raises `FOQM0002`, as it does when no module is found. An empty URI raises `FOQM0001`.

## Conformance

- **W3C QT4 test suite** (`fn-load-xquery-module`): 125 passed, 0 failed, 0 errors, 16 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:transform](/reference/fn/transform), [fn:function-lookup](/reference/fn/function-lookup)
