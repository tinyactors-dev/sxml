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
  { id: 'bundles', title: 'Application bundles (.fast)', lede: 'Inspect, open, mount, write, and execute portable precompiled .fast application bundles.' },
  { id: 'streaming', title: 'Chunked streaming I/O', lede: 'Install chunked output writers and incremental byte readers without buffering whole documents.' },
  { id: 'memory', title: 'Low-level counting allocator', lede: 'Allocate and release scratch or resolver-response buffers tracked by the processor leak counter.' },
]

function renderOwnershipDiagram(hostApi) {
  const compiledHandles = hostApi.objects.filter(o => o.phase === 'build-time')
  const coreCount = hostApi.operations.filter(op => op.tier === 'core').length
  const lowCount = hostApi.operations.length - coreCount
  const boxWidth = Math.floor((756 - (compiledHandles.length - 1) * 11) / Math.max(1, compiledHandles.length))
  const step = boxWidth + 11

  const compiledBoxes = compiledHandles.map((obj, i) => {
    const x = 22 + i * step
    const sub = obj.subtitle || obj.type.replace('sxml_host_', '')
    return [
      `<rect x="${x}" y="264" width="${boxWidth}" height="62" rx="7" class="ad-node ad-node--slate"/>`,
      `<text x="${x + 12}" y="285" class="ad-title">${escapeHtml(titleCase(obj.name))}</text>`,
      `<text x="${x + 12}" y="302" class="ad-sub">${escapeHtml(sub)}</text>`,
      `<text x="${x + 12}" y="317" class="ad-edge-lbl">reusable · serialized</text>`,
    ].join('\n    ')
  }).join('\n    ')

  return `<figure class="api-diagram" aria-label="SXML handle ownership and lifecycle graph">
  <figcaption class="api-diagram__cap">Handle ownership and lifetimes across every binding (${hostApi.objects.length} handles · ${coreCount} core / ${lowCount} low-level ops). Every processor-owned handle must be released before its Processor; opened Bundles can be mounted or run across processors.</figcaption>
  <svg class="api-diagram__svg" viewBox="0 0 800 346" role="img" aria-label="Processor outlives Value and five compiled program handles: Expression, Query, Stylesheet, Schema, and Schematron. Bundle archives mount onto or run on a Processor. Synchronous Resolver and Streaming callbacks attach to Processor.">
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
    <rect x="22" y="146" width="468" height="48" rx="7" class="ad-node ad-node--session"/>
    <text x="36" y="166" class="ad-title">Value</text>
    <text x="90" y="166" class="ad-sub">sxml_host_value</text>
    <text x="476" y="166" text-anchor="end" class="ad-edge-lbl">value_release</text>
    <text x="36" y="184" class="ad-sub">Owned XDM 4.0 document, node, atomic, map, array, or sequence</text>
    <rect x="504" y="146" width="274" height="48" rx="7" class="ad-node ad-node--session"/>
    <text x="518" y="166" class="ad-title">Bundle</text>
    <text x="580" y="166" class="ad-sub">sxml_host_bundle</text>
    <text x="764" y="166" text-anchor="end" class="ad-edge-lbl">bundle_close</text>
    <text x="518" y="184" class="ad-sub">Portable .fast archive · mount or run</text>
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
      ? obj.opens.map(fn => `<a href="/guide/host-abi#op-${escapeHtml(fn)}"><code>${escapeHtml(fn)}</code></a>`).join(', ')
      : `<a href="/guide/host-abi#op-${escapeHtml(obj.opens[0])}"><code>${escapeHtml(obj.opens[0])}</code></a> + ${obj.opens.length - 1} more`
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
  <p class="api-obj-card__life">${opensPreview} <span>→</span> <a href="/guide/host-abi#op-${escapeHtml(obj.closes)}"><code>${escapeHtml(obj.closes)}</code></a></p>
</article>`
  })
  return `<div class="api-obj-grid">\n${cards.join('\n')}\n</div>`
}

function renderBindingTable(hostApi, bindingMaps = {}) {
  const linkOf = (lang, name) => {
    if (!name) return '—'
    const map = bindingMaps[lang]
    const url = map?.get(name)?.url ?? map?.get(name)
    return url ? `<a href="${escapeHtml(url)}"><code>${escapeHtml(name)}</code></a>` : `<code>${escapeHtml(name)}</code>`
  }

  const handleRows = hostApi.objects.map(obj => {
    return `<tr><td><strong>${escapeHtml(titleCase(obj.name))}</strong></td><td><code>${escapeHtml(obj.type)}</code></td><td>${linkOf('javascript', obj.jsName)}</td><td>${linkOf('kotlin', obj.kotlinName)}</td><td>${linkOf('swift', obj.swiftName)}</td><td>${escapeHtml(obj.summary)}</td></tr>`
  })
  const extraRows = [
    `<tr><td><strong>Resolver</strong></td><td><code>sxml_host_resolve_function</code></td><td>${linkOf('javascript', 'Resolver')}</td><td>${linkOf('kotlin', 'Resolver')}</td><td>${linkOf('swift', 'Resolver')}</td><td>Synchronous callback for 16 resource kinds</td></tr>`,
    `<tr><td><strong>Side results</strong></td><td><code>sxml_host_side_result_list</code></td><td>${linkOf('javascript', 'UpdateSink')} · ${linkOf('javascript', 'Message')}</td><td>${linkOf('kotlin', 'UpdateSink')} · ${linkOf('kotlin', 'Message')}</td><td>${linkOf('swift', 'UpdateSink')} · ${linkOf('swift', 'Message')}</td><td>Secondary documents, updates, messages, and reports</td></tr>`,
  ]
  return `<table class="api-table"><thead><tr><th>Concept</th><th>C host (<code>sxml_host.h</code>)</th><th>JavaScript</th><th>Kotlin</th><th>Swift</th><th>Responsibility</th></tr></thead><tbody>\n${[...handleRows, ...extraRows].join('\n')}\n</tbody></table>`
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
        ? `<a class="api-thread-pill api-thread-pill--receiver" href="/guide/concepts#obj-${escapeHtml(op.receiver)}">${escapeHtml(op.receiver)}</a>`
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
  const parts = []
  for (const e of hostApi.enums) {
    const title = e.title || e.name
    const bindingNames = [
      e.jsName ? `JavaScript \`${e.jsName}\`` : null,
      e.kotlinName ? `Kotlin \`${e.kotlinName}\`` : null,
      e.swiftName ? `Swift \`${e.swiftName}\`` : null,
    ].filter(Boolean).join(' · ')
    const noteLine = [e.note, bindingNames ? `Bindings: ${bindingNames}.` : null, `Header: \`${e.header}\`.`]
      .filter(Boolean)
      .join(' ')
    const rows = e.values.map(v =>
      `| \`${v.value}\` | \`${v.name}\` | \`${v.label}\` | ${v.summary.replaceAll('|', '\\|')} |`,
    )
    parts.push([
      `### ${title} (\`${e.name}\`) {#enum-${e.name}}`,
      '',
      noteLine,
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
    'Complete source of `bindings/host/sxml_host.h`, browsable directly on-site. Return to [Concepts](/guide/concepts), [Host C ABI reference](/guide/host-abi), or inspect the [Host API XML spec](/guide/host-spec) and [machine-readable JSON](/api/host.json).',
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
    'Canonical XML specification (`bindings/host/api.xml`) checked against the C headers on every build and used to generate TypeScript, Kotlin, and Swift bindings. Return to [Concepts](/guide/concepts), [Host C ABI reference](/guide/host-abi), or inspect [`sxml_host.h`](/guide/host-header) and [machine-readable JSON](/api/host.json).',
    '',
    `${fence}xml`,
    specSource.trimEnd(),
    fence,
    '',
  ].join('\n')
  return { headerPage, specPage }
}

export function renderConceptsPage(hostApi, bindingMaps = {}) {
  const handleCount = hostApi.objects.length

  const markdown = [
    '# Concepts & Host API',
    '',
    `Every binding of \`sxml\` — JavaScript/WebAssembly, Kotlin/JVM, Swift, and custom C hosts — exposes the same ${handleCount} handles, synchronous resolver and streaming hooks, side-result pipeline, and ${hostApi.enums.length} shared enumerations. This page is generated directly from [\`bindings/host/api.xml\`](/guide/host-spec), which is checked against [\`bindings/host/sxml_host.h\`](/guide/host-header) on every build.`,
    '',
    'Browse on-site: [Public C API](/reference/c/) · [JavaScript API](/reference/javascript/) · [Swift API](/reference/swift/) · [Kotlin API](/reference/kotlin/) · [Host C ABI operations & structs](/guide/host-abi) · [Host C header](/guide/host-header) · [Host XML spec](/guide/host-spec) · [JSON](/api/host.json)',
    '',
    '## Handles & ownership {#objects}',
    '',
    'A `Processor` is the root runtime handle. It owns the counting allocator, name pool, item heap, enabled optional features, and last error and output buffers. Every `Value` and compiled program handle belongs to one `Processor` and must be released before the processor is destroyed. A `Bundle` holds an opened `.fast` archive and can be mounted on or executed by any `Processor`.',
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
    renderBindingTable(hostApi, bindingMaps),
    '',
    '## Shared enumerations {#enums}',
    '',
    `All ${hostApi.enums.length} enumerations are defined once in [\`bindings/host/api.xml\`](/guide/host-spec), checked against \`include/sxml/*.h\` and [\`bindings/host/sxml_host.h\`](/guide/host-header), and generated into TypeScript (\`generated.ts\`), Kotlin (\`Generated.kt\`), and Swift (\`Generated.swift\`).`,
    '',
    renderEnums(hostApi),
    '',
    '## Shared conformance scenarios {#scenarios}',
    '',
    `${hostApi.scenarios.length} declarative scenarios in [\`bindings/host/api.xml\`](/guide/host-spec) (exported to [\`/api/host.json\`](/api/host.json)) verify identical behavior across JavaScript, Kotlin, and Swift.`,
    '',
    renderScenarios(hostApi),
    '',
    '## Host C ABI reference {#host-abi}',
    '',
    `Looking to write a new language binding or call \`sxml_host.h\` directly? Read the complete [${hostApi.operations.length} host operations and ${hostApi.records.length} structs](/guide/host-abi), or browse [\`sxml_host.h\`](/guide/host-header) and [\`api.xml\`](/guide/host-spec).`,
    '',
  ].join('\n')

  const hostAbiPage = [
    '# Host C ABI Reference',
    '',
    `Complete operation and struct reference for [\`bindings/host/sxml_host.h\`](/guide/host-header), generated from [\`bindings/host/api.xml\`](/guide/host-spec). Return to [Concepts & Host API](/guide/concepts) for the ownership diagram, threading rules, cross-binding map, and shared enumerations.`,
    '',
    '## Host operations {#operations}',
    '',
    `${hostApi.operations.length} operations across ${GROUP_META.length} functional groups. Click any struct type in a parameter list to jump to its field table below.`,
    '',
    renderOperationGroups(hostApi),
    '',
    '## Host structs {#structs}',
    '',
    `${hostApi.records.length} request, configuration, and result structs from [\`bindings/host/sxml_host.h\`](/guide/host-header) with every field documented.`,
    '',
    renderRecords(hostApi),
    '',
  ].join('\n')

  const agentMarkdown = [
    '# Concepts & Host API',
    '',
    hostApi.summary,
    '',
    '## Handles',
    '',
    ...hostApi.objects.map(o => `- **${titleCase(o.name)}** (\`${o.type}\`, JS: \`${o.jsName || '—'}\`, Kotlin: \`${o.kotlinName || '—'}\`, Swift: \`${o.swiftName || '—'}\`, ${o.threading}, ${o.phase}): ${o.summary} Lifecycle: \`${o.opens.join('`, `')}\` -> \`${o.closes}\`.`),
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

  return { markdown, hostAbiPage, agentMarkdown }
}
