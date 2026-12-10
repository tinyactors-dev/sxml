const titleCase = name => name.charAt(0).toUpperCase() + name.slice(1)

const escapeHtml = text =>
  String(text)
    .replaceAll('&', '&amp;')
    .replaceAll('<', '&lt;')
    .replaceAll('>', '&gt;')
    .replaceAll('"', '&quot;')
    .replaceAll('{', '&#123;')
    .replaceAll('}', '&#125;')

const GROUP_META = [
  { id: 'lifecycle', title: 'Processor lifecycle & errors', lede: 'Create and destroy processors, query linked optional features, and inspect flat error records.' },
  { id: 'values', title: 'Values, parsing & serialization', lede: 'Parse XML into owned document nodes, construct validated strings, release values, and serialize.' },
  { id: 'xpath', title: 'XPath 4.0', lede: 'Compile an expression once with static namespaces and external variable declarations, then evaluate repeatedly.' },
  { id: 'xquery', title: 'XQuery 4.0 & Update', lede: 'Compile main modules, import libraries through the resolver, run queries or updates, and serialize with prolog declarations.' },
  { id: 'xslt', title: 'XSLT 4.0', lede: 'Compile stylesheets with static parameters and run apply-templates, call-template, or call-function transformations.' },
  { id: 'xsd', title: 'XSD 1.1 validation', lede: 'Compile one or more schema documents into a reusable schema handle and validate nodes or raw XML text.' },
  { id: 'schematron', title: 'ISO Schematron', lede: 'Compile phase-selected rule sets, inspect metadata, and validate documents into structured JSON findings.' },
  { id: 'exi', title: 'EXI 1.0 binary XML', lede: 'Encode trees as compact EXI streams and decode EXI streams back into document nodes.' },
  { id: 'streaming', title: 'Chunked streaming I/O', lede: 'Install chunked output writers and incremental byte readers without buffering whole documents.' },
  { id: 'memory', title: 'Low-level counting allocator', lede: 'Allocate and release scratch or resolver-response buffers tracked by the processor leak counter.' },
]

const BINDING_MAP = [
  { concept: 'Processor', c: 'sxml_host_processor', binding: 'Processor', notes: 'Owns allocator, name pool, features, and all child handles' },
  { concept: 'Value', c: 'sxml_host_value', binding: 'Value', notes: 'Owned XDM 4.0 document, node, atomic, map, array, or sequence' },
  { concept: 'Expression', c: 'sxml_host_expression', binding: 'XPathExpression', notes: 'Compiled XPath 4.0 expression, reusable across inputs' },
  { concept: 'Query', c: 'sxml_host_query', binding: 'XQuery', notes: 'Compiled XQuery 4.0 query or updating module' },
  { concept: 'Stylesheet', c: 'sxml_host_stylesheet', binding: 'Stylesheet', notes: 'Compiled XSLT 4.0 stylesheet with resolved modules' },
  { concept: 'Schema', c: 'sxml_host_schema', binding: 'Schema', notes: 'Compiled XSD 1.1 schema for validation and EXI' },
  { concept: 'Schematron', c: 'sxml_host_schematron', binding: 'Schematron', notes: 'Compiled ISO Schematron 2025 phase rule set' },
  { concept: 'Resolver', c: 'sxml_host_resolve_function', binding: 'Resolver', notes: 'Synchronous callback for 16 resource kinds' },
  { concept: 'Side results', c: 'sxml_host_side_result_list', binding: 'UpdateSink · Message', notes: 'Secondary documents, updates, messages, and reports' },
]

const KEY_ENUMS = [
  { name: 'sxml_status', title: 'Status codes', note: 'Returned by every fallible host operation and exposed as Status in Kotlin and Swift and SXML_STATUS in JavaScript.' },
  { name: 'sxml_resource_kind', title: 'Resource kinds', note: 'Passed to the host resolver to distinguish XML documents, modules, schemas, timezone/locale/collation tables, Full Text data, and EXI schemas.' },
  { name: 'sxml_host_side_result_kind', title: 'Side result kinds', note: 'Discriminates secondary outputs returned alongside a query, transformation, or validation result.' },
  { name: 'sxml_xslt_result_delivery', title: 'XSLT result delivery', note: 'Controls whether principal and secondary XSLT results arrive serialized, as raw XDM values, or wrapped as document trees.' },
  { name: 'sxml_validation_mode', title: 'Validation modes', note: 'Strict vs lax root assessment for XSD 1.1 validation.' },
  { name: 'sxml_validity', title: 'Validation outcomes', note: 'Resulting validity state of the assessed validation root.' },
  { name: 'sxml_exi_alignment', title: 'EXI alignments', note: 'Event and value layout options for EXI 1.0 streams.' },
  { name: 'sxml_source_location_policy', title: 'Source location policies', note: 'Controls whether parsed nodes retain line and column numbers (32 bytes per node).' },
]

const COMPILED_SUBTITLE = {
  expression: 'XPath 4.0',
  query: 'XQuery 4.0',
  stylesheet: 'XSLT 4.0',
  schema: 'XSD 1.1',
  schematron: 'ISO Schematron',
}

function renderOwnershipDiagram(hostApi) {
  const compiledHandles = hostApi.objects.filter(o => o.phase === 'build-time')
  const coreCount = hostApi.operations.filter(op => op.tier === 'core').length
  const lowCount = hostApi.operations.length - coreCount

  const compiledBoxes = compiledHandles.map((obj, i) => {
    const x = Math.round(22 + i * 153.5)
    const sub = COMPILED_SUBTITLE[obj.name] ?? obj.type.replace('sxml_host_', '')
    return [
      `<rect x="${x}" y="264" width="142" height="62" rx="7" class="ad-node ad-node--slate"/>`,
      `<text x="${x + 12}" y="285" class="ad-title">${escapeHtml(titleCase(obj.name))}</text>`,
      `<text x="${x + 12}" y="302" class="ad-sub">${escapeHtml(sub)}</text>`,
      `<text x="${x + 12}" y="317" class="ad-edge-lbl">reusable · serialized</text>`,
    ].join('\n    ')
  }).join('\n    ')

  return `<figure class="api-diagram" aria-label="SXML handle ownership and lifecycle graph">
  <figcaption class="api-diagram__cap">Handle ownership and lifetimes across every binding (${hostApi.objects.length} handles · ${coreCount} core / ${lowCount} low-level ops). Every handle is owned by one Processor and must be released before it.</figcaption>
  <svg class="api-diagram__svg" viewBox="0 0 800 346" role="img" aria-label="Processor outlives Value and five compiled program handles: Expression, Query, Stylesheet, Schema, and Schematron. Synchronous Resolver and Streaming callbacks attach to Processor.">
    <rect x="8" y="8" width="784" height="106" rx="10" class="ad-zone ad-zone--run"/>
    <text x="22" y="26" class="ad-zone-lbl ad-zone-lbl--pine">ROOT RUNTIME HANDLE · ONE THREAD AT A TIME (SERIALIZED)</text>
    <rect x="22" y="36" width="468" height="64" rx="8" class="ad-node ad-node--pine"/>
    <text x="36" y="57" class="ad-title">Processor</text>
    <text x="476" y="56" text-anchor="end" class="ad-edge-lbl">serialized · leak-counted</text>
    <text x="36" y="75" class="ad-sub">sxml_host_processor · allocator, name pool, features, scratch</text>
    <text x="36" y="91" class="ad-sub">processor_create → processor_destroy (0 live leaks)</text>
    <rect x="520" y="36" width="258" height="64" rx="8" class="ad-node ad-node--amber"/>
    <text x="534" y="57" class="ad-title">Host callbacks</text>
    <text x="764" y="56" text-anchor="end" class="ad-edge-lbl">non-reentrant</text>
    <text x="534" y="75" class="ad-sub">Resolver (16 resource kinds)</text>
    <text x="534" y="91" class="ad-sub">Output writer &amp; byte reader</text>
    <path d="M490 68 H513" class="ad-arrow ad-arrow--amber"/>
    <polygon points="513,64 520,68 513,72" class="ad-head ad-head--amber"/>
    <path d="M256 100 V131" class="ad-arrow ad-arrow--pine"/>
    <polygon points="252,130 256,137 260,130" class="ad-head ad-head--pine"/>
    <text x="266" y="123" class="ad-edge-lbl">outlives every value and compiled handle</text>
    <rect x="8" y="138" width="784" height="64" rx="10" class="ad-zone ad-zone--val"/>
    <rect x="22" y="146" width="756" height="48" rx="7" class="ad-node ad-node--session"/>
    <text x="36" y="166" class="ad-title">Value</text>
    <text x="90" y="166" class="ad-sub">sxml_host_value</text>
    <text x="764" y="166" text-anchor="end" class="ad-edge-lbl">sxml_host_value_release</text>
    <text x="36" y="184" class="ad-sub">Owned XDM 4.0 document, node, atomic value, map, array, or sequence</text>
    <path d="M256 202 V231" class="ad-arrow ad-arrow--pine ad-arrow--dash"/>
    <polygon points="252,230 256,237 260,230" class="ad-head ad-head--pine"/>
    <text x="266" y="223" class="ad-edge-lbl">passed into &amp; returned by compiled handles</text>
    <rect x="8" y="238" width="784" height="100" rx="10" class="ad-zone ad-zone--build"/>
    <text x="22" y="255" class="ad-zone-lbl">COMPILED PROGRAM HANDLES · COMPILE ONCE, REUSE MANY TIMES (${compiledHandles.length} HANDLES)</text>
    ${compiledBoxes}
  </svg>
</figure>`
}

function renderObjectCards(hostApi) {
  const cards = hostApi.objects.map(obj => {
    const myOps = hostApi.operations.filter(
      op => op.receiver === obj.name || obj.opens.includes(op.name),
    )
    const coreOps = myOps.filter(op => op.tier === 'core').length
    const lowOps = myOps.length - coreOps
    const phaseLabel = obj.phase === 'build-time' ? 'compiled' : 'runtime'
    const opensPreview = obj.opens.length <= 2
      ? obj.opens.map(fn => `<a href="#op-${escapeHtml(fn)}"><code>${escapeHtml(fn)}</code></a>`).join(', ')
      : `<a href="#op-${escapeHtml(obj.opens[0])}"><code>${escapeHtml(obj.opens[0])}</code></a> + ${obj.opens.length - 1} more`
    return `<article class="api-obj-card api-obj-card--${escapeHtml(obj.threading)}${obj.phase === 'build-time' ? ' api-obj-card--build' : ''}" id="obj-${escapeHtml(obj.name)}">
  <header class="api-obj-card__head">
    <h3>${escapeHtml(titleCase(obj.name))}</h3>
    <div class="api-pill-row">
      <span class="api-thread-pill api-thread-pill--${escapeHtml(phaseLabel)}">${escapeHtml(phaseLabel)}</span>
      <span class="api-thread-pill api-thread-pill--${escapeHtml(obj.threading)}">${escapeHtml(obj.threading)}</span>
    </div>
  </header>
  <p class="api-obj-card__type"><code>${escapeHtml(obj.type)}</code> · <span>${coreOps} core</span>${lowOps > 0 ? ` · <span>${lowOps} low-level</span>` : ''}</p>
  <p class="api-obj-card__desc">${escapeHtml(obj.summary)}</p>
  <p class="api-obj-card__life">${opensPreview} <span>→</span> <a href="#op-${escapeHtml(obj.closes)}"><code>${escapeHtml(obj.closes)}</code></a></p>
</article>`
  })
  return `<div class="api-obj-grid">\n${cards.join('\n')}\n</div>`
}

function renderLifetimeLegend() {
  return `<div class="api-legend-grid">
  <div class="api-legend-card">
    <h3>Threading contract</h3>
    <dl class="api-legend-list">
      <div>
        <dt><span class="api-thread-pill api-thread-pill--serialized">serialized</span></dt>
        <dd>One call at a time on a processor and all handles it created. Separate processors share no mutable state and run freely in parallel across threads.</dd>
      </div>
      <div>
        <dt><span class="api-thread-pill api-thread-pill--nonreentrant">non-reentrant</span></dt>
        <dd>Resolver, output writer, and byte reader callbacks run synchronously inside a call and must not invoke methods on the same processor.</dd>
      </div>
    </dl>
  </div>
  <div class="api-legend-card">
    <h3>Buffer &amp; handle lifetimes</h3>
    <dl class="api-legend-list">
      <div>
        <dt><code>owned</code></dt>
        <dd>Ownership transfers to the host; release every handle or allocation before destroying the processor.</dd>
      </div>
      <div>
        <dt><code>until-next-processor-call</code></dt>
        <dd>Borrowed view into processor scratch (<code>sxml_host_error_of</code>, <code>sxml_host_output_of</code>, side-result text views); invalidated by the next call on that processor.</dd>
      </div>
      <div>
        <dt><code>for-owner-life</code></dt>
        <dd>Borrowed view valid while its owning compiled handle stays alive (such as <code>sxml_host_schematron_describe</code>).</dd>
      </div>
      <div>
        <dt><code>for-call</code></dt>
        <dd>Caller-owned request structs and input buffers read only while the call is executing.</dd>
      </div>
    </dl>
  </div>
</div>`
}

function renderOperationGroups(hostApi) {
  const byGroup = new Map()
  for (const op of hostApi.operations) {
    const list = byGroup.get(op.group) ?? []
    list.push(op)
    byGroup.set(op.group, list)
  }
  const sections = []
  for (const group of GROUP_META) {
    const ops = byGroup.get(group.id)
    if (!ops || ops.length === 0) continue
    const cards = ops.map(op => {
      const sig = `${op.returns} ${op.name}(${op.params.map(p => `${p.type} ${p.name}`).join(', ')})`
      const detailsHtml = op.details.length > 0
        ? op.details.map(d => `<p class="api-op-card__detail">${escapeHtml(d)}</p>`).join('')
        : ''
      const paramsHtml = op.params.length > 0
        ? `<dl class="api-op-card__params">${op.params.map(p => {
          const recordName = p.type.match(/\bsxml_host_[a-z_]+\b/)?.[0]
          const isRecord = recordName && hostApi.records.some(r => r.name === recordName)
          const typeHtml = isRecord
            ? `<a href="#struct-${escapeHtml(recordName)}"><code>${escapeHtml(p.type)}</code></a>`
            : `<code>${escapeHtml(p.type)}</code>`
          return `<div><dt><code>${escapeHtml(p.name)}</code> ${typeHtml}</dt><dd>${escapeHtml(p.summary)}</dd></div>`
        }).join('')}</dl>`
        : ''
      const receiverPill = op.receiver
        ? `<a class="api-thread-pill api-thread-pill--receiver" href="#obj-${escapeHtml(op.receiver)}">${escapeHtml(op.receiver)}</a>`
        : ''
      const pills = [receiverPill, `<span class="api-thread-pill api-thread-pill--${op.tier === 'core' ? 'core' : 'low'}">${escapeHtml(op.tier)}</span>`].filter(Boolean).join('')
      const lines = [
        `<article class="api-op-card" id="op-${escapeHtml(op.name)}">`,
        `  <header class="api-op-card__head">`,
        `    <h4><code>${escapeHtml(op.name)}</code></h4>`,
        `    <div class="api-pill-row">${pills}</div>`,
        `  </header>`,
        `  <p class="api-op-card__summary">${escapeHtml(op.summary)}</p>`,
        `  <pre class="api-op-card__sig"><code>${escapeHtml(sig)}</code></pre>`,
        ...(paramsHtml ? [`  ${paramsHtml}`] : []),
        ...(detailsHtml ? [`  ${detailsHtml}`] : []),
        `</article>`,
      ]
      return lines.join('\n')
    })
    sections.push(`### ${group.title} {#group-${group.id}}\n\n${group.lede}\n\n<div class="api-op-list">\n${cards.join('\n')}\n</div>`)
  }
  return sections.join('\n\n')
}

function renderEnums(hostApi) {
  const enumByName = new Map(hostApi.enums.map(e => [e.name, e]))
  const parts = []
  for (const spec of KEY_ENUMS) {
    const e = enumByName.get(spec.name)
    if (!e) continue
    const rows = e.values.map(v =>
      `| \`${v.value}\` | \`${v.name}\` | \`${v.label}\` | ${v.summary.replaceAll('|', '\\|')} |`,
    )
    parts.push([
      `### ${spec.title} (\`${e.name}\`) {#enum-${e.name}}`,
      '',
      `${spec.note} Header: \`${e.header}\`.`,
      '',
      '| Value | C constant | Canonical label | Meaning |',
      '| --- | --- | --- | --- |',
      ...rows,
    ].join('\n'))
  }
  return parts.join('\n\n')
}

function renderScenarios(hostApi) {
  const rows = hostApi.scenarios.map(sc => {
    const feats = sc.features.length > 0 ? sc.features.map(f => `\`${f}\``).join(', ') : 'core'
    const outcome = sc.status === 'SXML_STATUS_OK'
      ? (sc.output ? `output \`${sc.output.replaceAll('|', '\\|')}\``
        : sc.validity ? `validity \`${sc.validity}\``
          : sc.valid ? `valid \`${sc.valid}\`` : '`OK`')
      : `\`${sc.status.replace('SXML_STATUS_', '')}\`${sc.code ? ` (\`${sc.code}\`)` : ''}`
    return `| \`${sc.id}\` | \`${sc.stepKind}\` | ${feats} | ${outcome} | ${sc.summary.replaceAll('|', '\\|')} |`
  })
  return [
    '| Scenario | Kind | Features | Expected outcome | Summary |',
    '| --- | --- | --- | --- | --- |',
    ...rows,
  ].join('\n')
}

function renderRecords(hostApi) {
  return hostApi.records.map(rec => {
    const rows = rec.fields.map(f =>
      `| \`${f.name}\` | \`${f.type.replaceAll('|', '\\|')}\` | ${f.summary.replaceAll('|', '\\|')} |`,
    )
    return [
      `### \`${rec.name}\` {#struct-${rec.name}}`,
      '',
      rec.summary || `Host ABI struct \`${rec.name}\`.`,
      '',
      '| Field | C type | Meaning |',
      '| --- | --- | --- |',
      ...rows,
    ].join('\n')
  }).join('\n\n')
}

export function renderHostSourcePages({ headerSource, specSource }) {
  const tick = String.fromCharCode(96)
  const fence = tick.repeat(3)
  const headerPage = [
    '---',
    'aside: false',
    '---',
    '',
    '# Host C Header (`sxml_host.h`)',
    '',
    'Complete source of `bindings/host/sxml_host.h`, browsable directly on-site. Return to [Concepts & Host API](/guide/concepts) or inspect the [Host API XML spec](/guide/host-spec) and [machine-readable JSON](/api/host.json).',
    '',
    `${fence}c`,
    headerSource.trimEnd(),
    fence,
    '',
  ].join('\n')
  const specPage = [
    '---',
    'aside: false',
    '---',
    '',
    '# Host API Specification (`api.xml`)',
    '',
    'Canonical XML specification (`bindings/host/api.xml`) checked against the C headers on every build and used to generate TypeScript, Kotlin, and Swift bindings. Return to [Concepts & Host API](/guide/concepts) or inspect [`sxml_host.h`](/guide/host-header) and [machine-readable JSON](/api/host.json).',
    '',
    `${fence}xml`,
    specSource.trimEnd(),
    fence,
    '',
  ].join('\n')
  return { headerPage, specPage }
}

export function renderConceptsPage(hostApi) {
  const bindingRows = BINDING_MAP.map(
    row => `<tr><td><strong>${escapeHtml(row.concept)}</strong></td><td><code>${escapeHtml(row.c)}</code></td><td><code>${escapeHtml(row.binding)}</code></td><td>${escapeHtml(row.notes)}</td></tr>`,
  ).join('\n')

  const markdown = [
    '# Concepts & Host API',
    '',
    'Every binding of `sxml` — JavaScript/WebAssembly, Kotlin/JVM, Swift, and custom C hosts — exposes the same seven processor-owned handles, synchronous resolver and streaming hooks, side-result pipeline, and shared enumerations. This page is generated directly from [`bindings/host/api.xml`](/guide/host-spec), which is checked against [`bindings/host/sxml_host.h`](/guide/host-header) on every build.',
    '',
    'Browse on-site: [Public C API](/reference/c/) · [JavaScript API](/reference/javascript/) · [Host C header (`sxml_host.h`)](/guide/host-header) · [Host XML spec (`api.xml`)](/guide/host-spec) · [Machine-readable JSON](/api/host.json)',
    '',
    '## Handles & ownership {#objects}',
    '',
    'A `Processor` is the root runtime handle. It owns the counting allocator, name pool, item heap, enabled optional features, and last error and output buffers. Every `Value` and every compiled program handle belongs to one `Processor` and must be released before the processor is destroyed.',
    '',
    renderOwnershipDiagram(hostApi),
    '',
    renderObjectCards(hostApi),
    '',
    '## Threading & lifetimes {#lifetimes}',
    '',
    'The host contract separates ownership from temporary scratch views so bindings can bridge C without unnecessary copies while guaranteeing deterministic cleanup (verified by `sxml_host_processor_destroy` returning `0` live allocations).',
    '',
    renderLifetimeLegend(),
    '',
    '## Across bindings {#bindings}',
    '',
    'Each language binding keeps idiomatic resource management (`dispose()` / `FinalizationRegistry` in JavaScript, `AutoCloseable` / `Cleaner` in Kotlin, ARC `deinit` + Swift 6 non-`Sendable` isolation in Swift) while exposing the same handles, enum values, and behavioral scenarios.',
    '',
    '<table class="api-table"><thead><tr><th>Concept</th><th>C host (<code>sxml_host.h</code>)</th><th>JS · Kotlin · Swift</th><th>Responsibility</th></tr></thead><tbody>\n' + bindingRows + '\n</tbody></table>',
    '',
    '## Host operations {#operations}',
    '',
    `${hostApi.operations.length} operations across ${GROUP_META.length} functional groups, all defined in [\`bindings/host/sxml_host.h\`](/guide/host-header). Click any struct type in a parameter list to jump to its field table below.`,
    '',
    renderOperationGroups(hostApi),
    '',
    '## Host structs {#structs}',
    '',
    `${hostApi.records.length} request, configuration, and result structs from [\`bindings/host/sxml_host.h\`](/guide/host-header) with every field documented.`,
    '',
    renderRecords(hostApi),
    '',
    '## Shared enumerations {#enums}',
    '',
    'These enumerations are defined once in [`bindings/host/api.xml`](/guide/host-spec), checked against `include/sxml/*.h` and [`bindings/host/sxml_host.h`](/guide/host-header), and generated into TypeScript (`generated.ts`), Kotlin (`Generated.kt`), and Swift (`Generated.swift`).',
    '',
    renderEnums(hostApi),
    '',
    '## Shared conformance scenarios {#scenarios}',
    '',
    `${hostApi.scenarios.length} declarative scenarios in [\`bindings/host/api.xml\`](/guide/host-spec) (exported to [\`/api/host.json\`](/api/host.json)) verify consistent behavior across JavaScript, Kotlin, and Swift.`,
    '',
    renderScenarios(hostApi),
    '',
  ].join('\n')

  const agentMarkdown = [
    '# Concepts & Host API',
    '',
    hostApi.summary,
    '',
    '## Handles',
    '',
    ...hostApi.objects.map(o => `- **${titleCase(o.name)}** (\`${o.type}\`, ${o.threading}, ${o.phase}): ${o.summary} Lifecycle: \`${o.opens.join('`, `')}\` -> \`${o.closes}\`.`),
    '',
    '## Operations',
    '',
    ...hostApi.operations.map(op => `- \`${op.name}\` [${op.group}, ${op.tier}${op.receiver ? ', receiver=' + op.receiver : ''}]: ${op.summary}`),
    '',
    '## Enumerations',
    '',
    renderEnums(hostApi),
    '',
    '## Scenarios',
    '',
    renderScenarios(hostApi),
    '',
  ].join('\n')

  return { markdown, agentMarkdown }
}
