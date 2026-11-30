---
title: XPath guide
outline: [2, 2]
---

<script setup>
import inputXml from './examples/icons.svg?raw'
import IconExercisePreview from '../.vitepress/theme/IconExercisePreview.vue'

const query = `declare namespace svg = "http://www.w3.org/2000/svg";
array {
  //svg:symbol[.//svg:path[starts-with(@fill, "#")]]
    /@id ! string(.)
}`
</script>

# XPath

Use XPath to select nodes and compute values from an XML document. An XPath expression can return nodes, strings, numbers, or a sequence of results.

## Find icons that ignore the theme

This SVG sprite contains three named symbols. Switch the preview between light and dark. Search and Check follow the theme through `currentColor`, while Warning keeps its hard-coded orange fill.

The predicate keeps a symbol if it contains a path whose `fill` starts with `#`. The last line reads the matching IDs into an array, which the preview uses to mark the icons.

<BookExercise :config="{ engine: 'xpath', program: query, inputXml, method: 'json' }" expanded>
  <template #preview="{ source, output }">
    <IconExercisePreview :source="source" :output="output" />
  </template>
</BookExercise>

Run XPath to find `warning`. Change its fill to `currentColor` in the input and run again. The match disappears. The [XSLT guide](/reference/xslt) shows how to make that edit across the sprite.

## Syntax reference

Browse the [XPath language reference](/reference/xpath-reference/) for operators, precedence, axes, node tests, and expression forms, each with a runnable example.

| Syntax | What it does | Example |
| --- | --- | --- |
| `/`, `//` | Follow a path or look among descendants | `/svg:svg/svg:symbol`, `//svg:symbol` |
| `@` | Select an attribute | `svg:symbol/@id` |
| `[condition]` | Filter nodes from the preceding step | `svg:symbol[@id = "warning"]` |
| `.` | Refer to the current item | `string(.)` |
| `!` | Evaluate an expression for each item | `svg:symbol/@id ! string(.)` |
| `count()`, `sum()` | Reduce a sequence to a number | `count(/svg:svg/svg:symbol)` |

Use `Q{uri}local-name` to match a name in a specific namespace, or `*:local-name` to match that local name in any namespace. The book uses the latter to inspect SpreadsheetML. [Read a payment row](/book/open-the-workbook#read-the-first-payment-row)

## Further reference

- [The sxml function catalog](/reference/#all-functions), including [`fn:count`](/reference/fn/count), [`fn:sum`](/reference/fn/sum), and [`fn:distinct-values`](/reference/fn/distinct-values)
- [XQuery](/reference/xquery) for assembling new trees from selected data
- [XPath 4.0 language draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html)
