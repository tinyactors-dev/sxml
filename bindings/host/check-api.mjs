#!/usr/bin/env node
// Validate bindings/host/api.xml against api.xsd and C headers, and check
// (or --update) the generated host API artifacts:
//   - bindings/host/api.json
//   - bindings/javascript/src/generated.ts
//   - bindings/kotlin/src/main/kotlin/dev/tinyactors/sxml/Generated.kt
//   - bindings/swift/Sources/Sxml/Generated.swift

import { execFileSync } from 'node:child_process';
import { existsSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const scriptDir = dirname(fileURLToPath(import.meta.url));
const repoRoot = resolve(scriptDir, '..', '..');

let update = false;
let sxmlBin = process.env.SXML_BIN || join(repoRoot, 'build/release/apps/sxml');
let clangBin = process.env.CLANG || 'clang';

for (const arg of process.argv.slice(2)) {
  if (arg === '--update') {
    update = true;
  } else if (arg.startsWith('--sxml=')) {
    sxmlBin = resolve(arg.slice('--sxml='.length));
  } else if (arg.startsWith('--clang=')) {
    clangBin = arg.slice('--clang='.length);
  } else {
    console.error(`unknown option: ${arg}`);
    process.exit(2);
  }
}

if (!existsSync(sxmlBin)) {
  console.error(`sxml binary not found: ${sxmlBin}`);
  process.exit(1);
}

function run(cmd, args, options = {}) {
  return execFileSync(cmd, args, {
    cwd: repoRoot,
    encoding: 'utf8',
    maxBuffer: 32 * 1024 * 1024,
    env: { ...process.env, CLANG: clangBin },
    ...options,
  });
}

const work = mkdtempSync(join(tmpdir(), 'sxml-api-check-'));
try {
  // 1. Validate bindings/host/api.xml against bindings/host/api.xsd.
  run(sxmlBin, ['validate', '--schema=bindings/host/api.xsd', 'bindings/host/api.xml']);

  // 2. Describe bindings/host/sxml_host.h, the five re-exported enum headers,
  //    and bindings/javascript/sxml_javascript.h via Clang AST + probes.
  const describeScript = join(scriptDir, 'api-describe.mjs');
  const describeSpecs = [
    { out: 'sxml_host.api.json', args: ['bindings/host/sxml_host.h', 'sxml_host_', 'include', '--layouts'] },
    { out: 'status.h.json', args: ['include/sxml/status.h', 'sxml_', 'include'] },
    { out: 'processor.h.json', args: ['include/sxml/processor.h', 'sxml_', 'include'] },
    { out: 'xslt.h.json', args: ['include/sxml/xslt.h', 'sxml_', 'include'] },
    { out: 'schema.h.json', args: ['include/sxml/schema.h', 'sxml_', 'include'] },
    { out: 'exi.h.json', args: ['include/sxml/exi.h', 'sxml_', 'include'] },
    { out: 'program.h.json', args: ['include/sxml/program.h', 'sxml_', 'include'] },
    { out: 'bundle.h.json', args: ['include/sxml/bundle.h', 'sxml_', 'include'] },
    { out: 'sxml_javascript.api.json', args: ['bindings/javascript/sxml_javascript.h', 'sxml_javascript_', 'include', 'bindings/host', '--layouts'] },
  ];

  const jsonPaths = {};
  for (const spec of describeSpecs) {
    const outPath = join(work, spec.out);
    const json = run(process.execPath, [describeScript, ...spec.args]);
    writeFileSync(outPath, json, 'utf8');
    jsonPaths[spec.out] = outPath;
  }

  // 3. Lint bindings/host/api.xml against the Clang descriptions.
  const describedParam = [
    jsonPaths['sxml_host.api.json'],
    jsonPaths['status.h.json'],
    jsonPaths['processor.h.json'],
    jsonPaths['xslt.h.json'],
    jsonPaths['schema.h.json'],
    jsonPaths['exi.h.json'],
    jsonPaths['program.h.json'],
    jsonPaths['bundle.h.json'],
  ].join(' ');

  const lintOut = run(sxmlBin, [
    'xquery',
    '--context-item=bindings/host/api.xml',
    `--param=described=${describedParam}`,
    '--method=text',
    'bindings/host/api-lint.xq',
  ]);
  process.stdout.write(lintOut);

  // 3b. Lint api.xml's <core> against every header of include/sxml/.
  const coreDescribed = readdirSync(join(repoRoot, 'include/sxml'))
    .filter(name => name.endsWith('.h'))
    .sort()
    .map(name => {
      const outPath = join(work, `core-${name}.json`);
      writeFileSync(outPath, run(process.execPath, [describeScript, `include/sxml/${name}`, 'sxml_', 'include', '--layouts']), 'utf8');
      return outPath;
    });
  process.stdout.write(run(sxmlBin, [
    'xquery',
    '--context-item=bindings/host/api.xml',
    `--param=described=${coreDescribed.join(' ')}`,
    '--method=text',
    '--allow-file-access',
    'bindings/host/api-core-lint.xq',
  ]));

  // 4. Generate and check/update target artifacts.
  const targets = [
    {
      name: 'json',
      path: 'bindings/host/api.json',
      extra: [`--param=host_described=${jsonPaths['sxml_host.api.json']}`],
    },
    {
      name: 'typescript',
      path: 'bindings/javascript/src/generated.ts',
      extra: [
        `--param=host_described=${jsonPaths['sxml_host.api.json']}`,
        `--param=js_described=${jsonPaths['sxml_javascript.api.json']}`,
      ],
    },
    {
      name: 'kotlin',
      path: 'bindings/kotlin/src/main/kotlin/dev/tinyactors/sxml/Generated.kt',
      extra: [],
    },
    {
      name: 'swift',
      path: 'bindings/swift/Sources/Sxml/Generated.swift',
      extra: [],
    },
  ];

  // sxml_call, through which bindings call core (D342), from api.xml's <core>.
  // The layout tables measure the frames of the header generated now, so one
  // --update brings every file up to date.
  const callScript = 'bindings/host/call-generate.xq';
  const callHeader = join(work, 'sxml_call.h');
  writeFileSync(callHeader, run(sxmlBin, [
    'xquery', '--context-item=bindings/host/api.xml', '--param=target=c-header', '--method=text', callScript,
  ]), 'utf8');
  const callDescribed = join(work, 'sxml_call.json');
  writeFileSync(callDescribed, run(process.execPath, [describeScript, callHeader, 'sxml_', 'include', '--layouts']), 'utf8');
  const layoutsParam = `--param=described=${[callDescribed, ...coreDescribed].join(' ')}`;
  targets.push(
    { name: 'c-header', path: 'bindings/host/sxml_call.h', extra: [], script: callScript },
    { name: 'c-source', path: 'bindings/host/sxml_call.c', extra: [], script: callScript },
    { name: 'kotlin-layout', path: 'bindings/kotlin/src/main/kotlin/dev/tinyactors/sxml/CoreLayout.kt',
      extra: ['--allow-file-access', layoutsParam], script: callScript },
    { name: 'typescript-layout', path: 'bindings/javascript/src/core-layout.ts',
      extra: ['--allow-file-access', layoutsParam], script: callScript },
  );

  let stale = 0;
  for (const t of targets) {
    const generated = run(sxmlBin, [
      'xquery',
      '--context-item=bindings/host/api.xml',
      `--param=target=${t.name}`,
      ...t.extra,
      '--method=text',
      t.script ?? 'bindings/host/api-generate.xq',
    ]);
    const dest = join(repoRoot, t.path);
    if (update) {
      writeFileSync(dest, generated, 'utf8');
      console.log(`updated ${t.path}`);
    } else {
      const current = existsSync(dest) ? readFileSync(dest, 'utf8') : null;
      if (current !== generated) {
        console.error(`stale generated file: ${t.path} (run node bindings/host/check-api.mjs --update)`);
        stale++;
      }
    }
  }

  if (stale > 0) {
    process.exit(1);
  }
  if (!update) {
    console.log('api: all generated binding artifacts are up to date');
  }
} finally {
  rmSync(work, { recursive: true, force: true });
}
