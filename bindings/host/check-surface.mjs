#!/usr/bin/env node
// Compares the bindings' surface in bindings/host/api.xml (D341) with each
// binding's public API as its compiler sees it: the JavaScript package
// through TypeScript's checker, the Swift package through its symbol graph,
// the Kotlin sources through the reference pages' reader. Fails on a member,
// option or protocol a binding lacks without a reason in the surface, and on
// a public member of a surface class the surface does not list.
//
// Usage: node bindings/host/check-surface.mjs --sxml=SXML --swift-symbols=FILE
// Fails when the website's packages (TypeScript) are not installed: with no
// CI, a check that cannot run must fail, not skip.

import { execFileSync } from 'node:child_process';
import { existsSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const scriptDirectory = dirname(fileURLToPath(import.meta.url));
const root = resolve(scriptDirectory, '..', '..');

let sxml = '';
let swiftSymbols = '';
for (const argument of process.argv.slice(2)) {
  if (argument.startsWith('--sxml=')) {
    sxml = resolve(argument.slice('--sxml='.length));
  } else if (argument.startsWith('--swift-symbols=')) {
    swiftSymbols = resolve(argument.slice('--swift-symbols='.length));
  } else {
    console.error(`check-surface: unknown option ${argument}`);
    process.exit(2);
  }
}
if (!existsSync(join(root, 'website/node_modules/typescript'))) {
  console.error('check-surface: the website packages are not installed, so the JavaScript and Kotlin surfaces cannot be read (npm ci in website/)');
  process.exit(1);
}
if (!existsSync(sxml) || !existsSync(swiftSymbols)) {
  console.error('check-surface: --sxml and --swift-symbols must name existing files');
  process.exit(2);
}

const { readJavaScript } = await import(join(root, 'website/scripts/documentation/js-api.mjs'));
const { readKotlin } = await import(join(root, 'website/scripts/documentation/kotlin-api.mjs'));

// The surface, as JSON.
const surfaceQuery = `
declare namespace api = "https://www.tinyactors.dev/ns/sxml/api";
declare option output:method "json";
declare function local:names($e as element()) as map(*) {
  map:merge(for $a in $e/(@name, @swift-name, @kotlin-name, @js-absent, @swift-absent, @kotlin-absent)
            return map:entry(local-name($a), string($a)))
};
map {
  "classes": array { for $c in /api:api/api:surface/api:class return map:merge((local:names($c), map {
    "constructor": array { for $o in $c/api:constructor/api:option return local:names($o) },
    "constructorOptions": string($c/api:constructor/@js-options),
    "members": array { for $m in $c/api:member return map:merge((local:names($m), map {
      "jsOptions": string($m/@js-options),
      "options": array { for $o in $m/api:option return local:names($o) } })) } })) },
  "protocols": array { for $p in /api:api/api:surface/api:protocol return local:names($p) }
}`;
const surface = JSON.parse(execFileSync(sxml, [
  'xquery', `--context-item=${join(root, 'bindings/host/api.xml')}`, `--expression=${surfaceQuery}`,
], { encoding: 'utf8' }));

// --------------------------------------------------- What each binding has

const typeDirectory = mkdtempSync(join(tmpdir(), 'sxml-surface-'));
const javaScript = readJavaScript(root, typeDirectory);
rmSync(typeDirectory, { recursive: true, force: true });
const kotlin = readKotlin(root);
const graph = JSON.parse(readFileSync(swiftSymbols, 'utf8')).symbols;

const baseName = (name) => name.split('.').pop().replace(/\(.*$/, '');
const isMember = (kind) => ['method', 'property', 'getter'].includes(kind);

/** The public members of a class: base name -> their signatures. */
function members(binding, className) {
  const found = new Map();
  const add = (name, signature) => found.set(name, [...(found.get(name) ?? []), signature]);
  if (binding === 'swift') {
    for (const symbol of graph) {
      const path = symbol.pathComponents;
      if (path.length === 2 && path[0] === className &&
          /^swift\.(method|property|type\.method|type\.property)$/.test(symbol.kind.identifier)) {
        add(baseName(path[1]), path[1]);
      }
    }
    return found;
  }
  for (const symbol of binding === 'js' ? javaScript : kotlin) {
    if (symbol.owner?.split('.')[0] === className && isMember(symbol.kind)) {
      add(baseName(symbol.name), symbol.signature ?? '');
    }
  }
  return found;
}

/** The parameter names of signatures (Swift: argument labels). */
function parameterNames(binding, signatures) {
  const names = new Set();
  for (const signature of signatures) {
    if (binding === 'swift') {
      for (const label of (signature.match(/\((.*)\)/)?.[1] ?? '').split(':')) {
        if (label) names.add(label);
      }
    } else {
      for (const match of signature.matchAll(/(?:^|[(,\n])\s*(?:va(?:l|r)\s+)?([A-Za-z_]\w*)\s*:/g)) {
        names.add(match[1]);
      }
    }
  }
  return names;
}

/** The options a binding takes for a member, or its constructor. */
function options(binding, className, member, jsOptions) {
  if (binding === 'js') {
    return new Set(javaScript.filter((symbol) => symbol.owner?.split('.')[0] === jsOptions && symbol.kind === 'property')
      .map((symbol) => baseName(symbol.name)));
  }
  if (member === undefined) {
    if (binding === 'swift') {
      return parameterNames('swift', graph.filter((symbol) => symbol.pathComponents[0] === className &&
        symbol.kind.identifier === 'swift.init').map((symbol) => symbol.pathComponents[1]));
    }
    return parameterNames('kotlin', kotlin.filter((symbol) => symbol.name === className).map((symbol) => symbol.signature));
  }
  return parameterNames(binding, members(binding, className).get(member) ?? []);
}

/** Whether a binding has a type of this name. */
function hasType(binding, name) {
  if (binding === 'swift') {
    return graph.some((symbol) => symbol.pathComponents.join('.') === name);
  }
  return (binding === 'js' ? javaScript : kotlin).some((symbol) => symbol.name === name && !isMember(symbol.kind));
}

// ------------------------------------------------------------- The check

const bindings = ['js', 'swift', 'kotlin'];
const nameIn = (binding, entry) => (binding === 'js' ? entry.name : entry[`${binding}-name`] ?? entry.name);
const absent = (binding, entry) => entry[`${binding}-absent`];
const problems = [];

for (const entry of surface.classes) {
  for (const binding of bindings) {
    if (absent(binding, entry)) continue;
    const className = nameIn(binding, entry);
    if (!hasType(binding, className)) {
      problems.push(`${binding}: no class ${className}`);
      continue;
    }
    const found = members(binding, className);
    const listed = new Set();
    for (const member of entry.members) {
      const memberName = nameIn(binding, member);
      listed.add(memberName);
      if (absent(binding, member)) continue;
      if (!found.has(memberName)) {
        problems.push(`${binding}: ${className} has no ${memberName} (surface: ${entry.name}.${member.name})`);
        continue;
      }
      const taken = member.options.length ? options(binding, className, memberName, member.jsOptions) : new Set();
      for (const option of member.options) {
        if (!absent(binding, option) && !taken.has(nameIn(binding, option))) {
          problems.push(`${binding}: ${className}.${memberName} takes no ${nameIn(binding, option)}`);
        }
      }
    }
    if (entry.constructor.length) {
      const taken = options(binding, className, undefined, entry.constructorOptions);
      for (const option of entry.constructor) {
        if (!absent(binding, option) && !taken.has(nameIn(binding, option))) {
          problems.push(`${binding}: ${className}'s constructor takes no ${nameIn(binding, option)}`);
        }
      }
    }
    for (const memberName of found.keys()) {
      if (!listed.has(memberName)) {
        problems.push(`${binding}: ${className}.${memberName} is public but not in api.xml's surface`);
      }
    }
  }
}
for (const protocol of surface.protocols) {
  for (const binding of bindings) {
    if (!absent(binding, protocol) && !hasType(binding, nameIn(binding, protocol))) {
      problems.push(`${binding}: no ${nameIn(binding, protocol)} (surface: protocol ${protocol.name})`);
    }
  }
}

if (problems.length) {
  console.error(`check-surface: the bindings differ from api.xml's surface:\n  ${problems.join('\n  ')}`);
  process.exit(1);
}
console.log(`check-surface: ${surface.classes.length} classes and ${surface.protocols.length} protocols match in JavaScript, Swift and Kotlin`);
