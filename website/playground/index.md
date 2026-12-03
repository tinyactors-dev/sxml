---
title: SXML playground
aside: false
sidebar: false
description: Explore Estonia, investigate real Kubernetes CI reports, and turn data into SVG in your browser.
---

<script setup>
import OsmPlayground from '../.vitepress/theme/OsmPlayground.vue'
</script>

<div class="estonia-page">

# SXML playground

<nav class="playground-sections" aria-label="Playground sections">
  <a href="#query-your-way-across-estonia">
    <strong>Explore Estonia</strong>
    <span>Query towns, railways, and lighthouses on a map.</span>
  </a>
  <a href="/playground/kubernetes">
    <strong>Investigate Kubernetes CI</strong>
    <span>Compare real test runs and trace a failure back to its report.</span>
  </a>
  <a href="/playground/visualize">
    <strong>Make art with SVG</strong>
    <span>Print patterns, remix palettes, and light up a firefly garden.</span>
  </a>
</nav>

## Query your way across Estonia

Run a query to trace the rail network, find lighthouses, or count settlements. Then edit it and see what changes. SXML runs the query in your browser.

</div>

<OsmPlayground />

Data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), available under the [ODbL](https://opendatacommons.org/licenses/odbl/1-0/). The playground uses a compact selection from [Geofabrik’s Estonia extract](https://download.geofabrik.de/europe/estonia.html) on 1 December 2026. Boundaries are from [Natural Earth](https://www.naturalearthdata.com/). [Dataset and reproduction steps](/playground/data)

<div class="estonia-primer">

## XQuery primer

XQuery reads values and constructs a result. In this playground, the input is an XML document with one `estonia` element. It has `place` children for selected named OSM nodes and `rail` children for main railway ways.

### Select and filter

A slash follows a level of the tree. A predicate in square brackets keeps the matching items. An at-sign selects an attribute. This expression returns the names of the cities.

```xquery
/estonia/place[@kind = "city"]/@name ! string(.)
```

Try changing `city` to `lighthouse`. The bang evaluates the expression to its right once per item, with `.` standing for that item.

### Build a table

Use `for` to name each item, `where` to filter, `order by` to sort, and `return` to say what each item contributes. An array of maps turns into rows and columns in the viewer.

```xquery
array {
  for $place in /estonia/place
  where starts-with($place/@name, "T")
  order by string($place/@name)
  return map {
    "name": string($place/@name),
    "kind": string($place/@kind)
  }
}
```

### Put the result on a map

Add numeric `longitude` and `latitude` fields to each row and choose **Map**. Convert the untyped coordinate attributes with `xs:decimal()`. For lines or polygons, return a GeoJSON feature or collection. GeoJSON coordinate arrays put longitude first, as the **Main railways** query shows. **Raw** shows the serialized answer for any query.

For a chart, try **Count by kind**, which returns a `label` and numeric `value` for each bar. To see the other shapes the viewer understands, open the [SVG art studio](/playground/visualize).

### Look up a construct

| To do this | Use |
| --- | --- |
| Select child elements and attributes | [XPath paths and predicates](/reference/xpath-reference/) |
| Bind names, filter, sort, or group rows | [XQuery expressions and FLWOR](/reference/xquery) |
| Count, compare, or convert values | [Functions and operators](/reference/) |
| Construct a new XML document from a query | [Dependency report exercise](/book/query-the-calculation) |

</div>

<style>
.VPDoc:has(.estonia-page) > .container { max-width: 1220px !important; }
.VPDoc:has(.estonia-page) > .container > .content { width: 100%; max-width: 1170px !important; }
.estonia-page { max-width: 49rem; }
.estonia-page h1 { font-family: Newsreader, Georgia, serif; font-size: clamp(2.6rem, 6vw, 5rem); font-weight: 450; line-height: .96; letter-spacing: -.045em; }
.estonia-page p { max-width: 43rem; color: var(--fg-2); font-size: 1.08rem; line-height: 1.55; }
.estonia-primer { max-width: 49rem; }
.playground-sections { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 15rem), 1fr)); gap: .7rem; margin: 1.15rem 0 1.65rem; }
.playground-sections a { display: grid; gap: .24rem; align-content: start; padding: .8rem .9rem; color: var(--fg-1); text-decoration: none; background: var(--surface-1); border: 1px solid var(--border-1); }
.playground-sections a:is(:hover, :focus-visible) { border-color: var(--accent); }
.playground-sections span { font-size: .86rem; line-height: 1.4; font-weight: 400; color: var(--fg-2); }
</style>
