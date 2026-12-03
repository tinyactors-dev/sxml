---
title: SVG art studio
aside: false
sidebar: false
description: Make generative SVG art with XQuery and XSLT. Change palettes, reshape patterns, and light up an interactive firefly garden.
---

<script setup>
import SvgPlayground from '../.vitepress/theme/SvgPlayground.vue'
</script>

<div class="visualize-page">

[← Playground](/playground/)

# SVG art studio

Print a rosette from a single petal, draw a tide from waves, or make a quilt from a single tile. Change the palette, repeat a motif, and shift the phase to see what the program does. In **Firefly garden**, enable SVG scripts and tap the lights to wake them up.

</div>

<SvgPlayground />

## Open up an artwork

- **Petal press** uses the XQuery helper `local:petal()` to turn an angle and a color into a new `<use>` element. Every petal points to the same path in `<defs>`. Try doubling the rotation in the call to `local:petal()`.
- **Signal tide** uses `local:wave()` to sample two waves and join the points into SVG path commands. Change a multiplier inside the sine or cosine call and watch the contours move. [math:sin](/reference/math/sin) · [math:cos](/reference/math/cos)
- **Patchwork** passes each tile’s position and rotation to an XSLT named template. Change the arc or replace it with a different SVG path and draw the quilt again. [xsl:call-template](/reference/xslt-reference/call-template)
- **Firefly garden** generates focusable SVG groups with XQuery. The finished SVG contains JavaScript that listens for clicks and key presses, toggles a CSS class, and updates `aria-pressed`. Choose **Edit XQuery** to change the script, redraw the artwork, and enable SVG scripts again. The script runs inside an isolated frame after you enable it.

**Edit XML** changes the input, **Edit XQuery** or **Edit XSLT** changes the program, and **Generated SVG** shows the finished document you can copy.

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
.VPDoc:has(.visualize-page) > .container > .content { width: 100%; max-width: 1130px !important; }
.visualize-page { max-width: 46rem; }
.visualize-page h1 { font-family: Newsreader, Georgia, serif; font-size: clamp(2.6rem, 6vw, 4.7rem); font-weight: 450; line-height: .96; letter-spacing: -.042em; }
</style>
