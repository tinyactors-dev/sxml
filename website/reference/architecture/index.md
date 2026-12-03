<script setup>
import ArchitectureMap from '../../.vitepress/theme/ArchitectureMap.vue'
</script>

# SXML architecture

SXML reads structured data, runs a query or transformation, and writes the result. The CLI, native applications, and JavaScript through WebAssembly all use the same engine. The steps share a data model called XDM, which lets a program work with both document trees and ordinary values such as strings and numbers.

<ArchitectureMap />

## Follow a query

An XPath such as `exists(/osm/node[@id = $id])` asks whether any matching node exists. The planner can use the demand of [`fn:exists`](/reference/fn/exists) to stop after the first match. A retained tree can support a suitable index for repeated lookups. A sequential source can scan until it has enough information to answer. Each path must preserve the observable result and error behavior.

- [Plan and execute queries](/guide/execution)
- [Choose streaming, retained trees, or storage](/guide/workloads)
- [Try the Estonia OpenStreetMap playground](/playground/)
- [Build a compiler from grammar to native object](/book/c-compiler)
- [Read the benchmark methods and results](https://github.com/tinyactors-dev/sxml/tree/main/tests/bench/instructions/osm)
