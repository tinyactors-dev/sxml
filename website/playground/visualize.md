---
title: Turn data into SVG
aside: false
sidebar: false
description: Turn real Kubernetes CI counts into SVG with editable XQuery and XSLT, then use the same result viewer for charts, maps, and graphs.
---

<script setup>
import SvgPlayground from '../.vitepress/theme/SvgPlayground.vue'
</script>

<div class="visualize-page">

[← Playground](/playground/)

# Turn data into SVG

Six Kubernetes CI runs produced one failure between them. The input XML gives you each run’s time and its failure count. Use **XQuery** to construct an SVG or **XSLT** to transform the same XML into one. Both programs place a dot and a line for each run.

1. Run either program to draw the chart.
2. Change a `failures` value in **Input XML** and run it again. The chart recalculates its vertical scale.
3. Switch from **SVG** to **Source** to see and copy the generated markup. Try changing the dot’s radius or color in the program.

</div>

<SvgPlayground />

## Choose what your query returns

The shared result viewer enables a view based on the shape of the result. You can try these shapes by editing a query in the playground. [Kubernetes CI playground](/playground/kubernetes) · [Estonia playground](/playground/)

| View | What your program returns |
| --- | --- |
| Table | An array of maps. Each map supplies a row. |
| Chart | Rows with a string `label` and numeric `value` for bars, or numeric `x` and `y` for a scatter or line chart. Add a `label` to name a point. Charts accept up to 200 rows. |
| Map | Rows with numeric `longitude` and `latitude` (or `lon` and `lat`), or GeoJSON geometries, features, or a feature collection. The map fits the returned coordinates. Results outside the Estonia background use a coordinate grid. |
| Graph | A map with `type` set to `Graph`, a `nodes` array, and an `edges` array. Use unique string node IDs and reference those IDs from edges. Graphs accept up to 80 nodes and 300 edges. |
| SVG | One SVG root element in the `http://www.w3.org/2000/svg` namespace. Use a `viewBox` for sizing and add a `title` to describe the image. The preview runs in browser image mode. |

### Describe a relationship with a graph

This small example uses the same shape as **Run–test graph** in the Kubernetes playground. A node’s optional `group` places it with related nodes. Use `caption` for a short label in the diagram and `label` for the full name. An edge’s optional `label` describes the connection, and `alert: true` highlights it.

```xquery
map {
  "type": "Graph",
  "nodes": [
    map { "id": "run-1", "label": "05:57 UTC", "group": "Runs" },
    map { "id": "quota", "label": "ResourceQuota", "group": "Tests" }
  ],
  "edges": [
    map { "source": "run-1", "target": "quota", "label": "failed", "alert": true() }
  ]
}
```

[XQuery guide](/reference/xquery) · [XSLT guide](/reference/xslt)

<style>
.VPDoc:has(.visualize-page) > .container { max-width: 1220px !important; }
.VPDoc:has(.visualize-page) > .container > .content { width: 100%; max-width: 1030px !important; }
.visualize-page { max-width: 46rem; }
.visualize-page h1 { font-family: Newsreader, Georgia, serif; font-size: clamp(2.6rem, 6vw, 4.7rem); font-weight: 450; line-height: .96; letter-spacing: -.042em; }
</style>
