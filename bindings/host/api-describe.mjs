#!/usr/bin/env node
// node bindings/host/api-describe.mjs HEADER PREFIX [INCLUDE...] [--layouts]
//
// Reads a C header with clang (-ast-dump=json + constant/layout probes) and
// prints a c-api/1 JSON description on stdout, matching tinyscript's
// tools/api-describe.rb and mise/lib/c_api.rb format:
//   format     "c-api/1"
//   header     header path as passed
//   targets    ["x86_64", "aarch64", "wasm32"] (when --layouts is passed)
//   functions  sorted [{ name, returns, params: [{ name, type }] }]
//   types      sorted [{ name, kind, fields?, constants?, type?, layout? }]
//   constants  sorted [{ name, value }]

import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { basename, dirname, resolve } from 'node:path';

const FORMAT = 'c-api/1';
const NATIVE = 'x86_64-unknown-linux-gnu';
const LAYOUTS = {
  x86_64: NATIVE,
  aarch64: 'aarch64-unknown-linux-gnu',
  wasm32: 'wasm32-unknown-unknown',
};

const args = process.argv.slice(2);
const withLayouts = args.includes('--layouts');
const positional = args.filter(arg => arg !== '--layouts');
const [headerArg, prefix, ...includes] = positional;
if (!headerArg || !prefix) {
  console.error('usage: node bindings/host/api-describe.mjs HEADER PREFIX [INCLUDE...] [--layouts]');
  process.exit(1);
}

const clang = process.env.CLANG || 'clang';
const headerPath = resolve(headerArg);
const headerDir = dirname(headerPath);
const includeDirs = [headerDir, ...includes.map(dir => resolve(dir))];

function clangFlags(target) {
  return [
    `--target=${target}`,
    '-ffreestanding',
    '-std=c17',
    '-xc',
    ...includeDirs.map(dir => `-I${dir}`),
  ];
}

function runClang(clangArgs, input) {
  return execFileSync(clang, clangArgs, {
    input,
    encoding: 'utf8',
    maxBuffer: 64 * 1024 * 1024,
    stdio: ['pipe', 'pipe', 'pipe'],
  });
}

function portableType(type) {
  if (!type) return type;
  // Clang 18 repeats the tag in "union (unnamed union at ...)"; Clang 22 omits it.
  return type
    .replace(/\b(union|struct) \(unnamed \1 at /g, '$1 (unnamed at ')
    .replace(/\((unnamed|anonymous)((?: \w+)?) at .*?([^\\/]+:\d+:\d+)\)/g, '($1$2 at $3)');
}

function locationFile(loc) {
  const point = loc?.expansionLoc ?? loc;
  return point?.file ? resolve(point.file) : null;
}

function walk(node, visit) {
  visit(node);
  if (Array.isArray(node.inner)) {
    for (const child of node.inner) {
      walk(child, visit);
    }
  }
}

function findFirst(node, predicate) {
  if (predicate(node)) return node;
  if (Array.isArray(node.inner)) {
    for (const child of node.inner) {
      const found = findFirst(child, predicate);
      if (found) return found;
    }
  }
  return null;
}

function parseAST(target) {
  const stdout = runClang([
    ...clangFlags(target),
    '-Xclang',
    '-ast-dump=json',
    '-fsyntax-only',
    headerPath,
  ]);
  return JSON.parse(stdout);
}

function evaluateExpressions(expressions, target) {
  if (expressions.length === 0) return {};
  let candidates = [...expressions];
  const flags = clangFlags(target);
  for (let attempt = 0; attempt < 3; attempt += 1) {
    const lines = [
      `#include "${basename(headerPath)}"`,
      '#include <stddef.h>',
      ...candidates.map((expr, index) => `enum { c_api_probe_${index} = (${expr}) };`),
      '',
    ];
    let stdout;
    try {
      stdout = runClang(
        [...flags, '-Wno-everything', '-Xclang', '-ast-dump=json', '-fsyntax-only', '-'],
        lines.join('\n'),
      );
    } catch (error) {
      const stderr = String(error.stderr ?? '');
      const bad = new Set();
      for (const match of stderr.matchAll(/<stdin>:(\d+):/g)) {
        bad.add(Number(match[1]) - 3);
      }
      if (bad.size === 0) {
        throw new Error(`cannot evaluate expressions:\n${stderr}`);
      }
      candidates = candidates.filter((_, index) => !bad.has(index));
      if (candidates.length === 0) return {};
      continue;
    }
    const root = JSON.parse(stdout);
    const values = {};
    walk(root, node => {
      const match = /^c_api_probe_(\d+)$/.exec(node.name ?? '');
      if (!match) return;
      const constant = findFirst(node, child => child.kind === 'ConstantExpr');
      if (!constant) return;
      values[candidates[Number(match[1])]] = Number(constant.value);
    });
    return values;
  }
  throw new Error('cannot evaluate expressions after retries');
}

const root = parseAST(NATIVE);
const nodesById = new Map();
walk(root, node => {
  if (node.id) nodesById.set(node.id, node);
});

// The file each node starts in. Clang prints a location's file only when it
// differs from the location printed before it, in the order of the dump.
const fileOfNode = new Map();
{
  let file = null;
  const see = point => {
    for (const p of [point, point?.spellingLoc, point?.expansionLoc]) {
      if (p?.file) file = resolve(p.file);
    }
  };
  walk(root, node => {
    see(node.loc);
    see(node.range?.begin);
    if (node.id) fileOfNode.set(node.id, file);
    see(node.range?.end);
  });
}
const sources = new Map();
function sourceText(file) {
  if (!sources.has(file)) sources.set(file, readFileSync(file, 'utf8'));
  return sources.get(file);
}

// Splits a parameter list at the commas outside parentheses.
function splitParameters(list) {
  const parts = [];
  let depth = 0;
  let start = 0;
  for (let i = 0; i < list.length; i += 1) {
    if (list[i] === '(') depth += 1;
    else if (list[i] === ')') depth -= 1;
    else if (list[i] === ',' && depth === 0) {
      parts.push(list.slice(start, i).trim());
      start = i + 1;
    }
  }
  parts.push(list.slice(start).trim());
  return parts.filter(part => part !== '' && part !== 'void');
}

// A function-pointer field's signature: its return type and parameter types
// as clang reads them, each parameter named as the header names it.
function callbackSignature(field) {
  const type = portableType(field.type?.qualType ?? '');
  const match = /^(.*?)\s*\(\*\)\((.*)\)$/s.exec(type);
  if (!match) return null;
  const types = splitParameters(match[2]);
  const file = fileOfNode.get(field.id);
  const begin = field.range?.begin?.offset;
  const end = field.range?.end?.offset;
  let names = types.map(() => '');
  if (file && begin !== undefined && end !== undefined) {
    const text = sourceText(file).slice(begin, end + 1);
    const list = /\(\s*\*\s*\w+\s*\)\s*\(([\s\S]*)\)\s*$/.exec(text);
    if (list) {
      const declared = splitParameters(list[1]);
      if (declared.length === types.length) {
        names = declared.map(part => {
          const name = /([A-Za-z_]\w*)\s*$/.exec(part)?.[1] ?? '';
          const rest = part.slice(0, part.length - name.length).trim();
          return rest === '' || rest === 'const' ? '' : name;
        });
      }
    }
  }
  return {
    returns: match[1],
    params: types.map((paramType, index) => ({ name: names[index], type: paramType })),
  };
}

function describeField(field) {
  const entry = { name: field.name ?? '', type: portableType(field.type?.qualType ?? '') };
  const signature = callbackSignature(field);
  return signature ? { ...entry, ...signature } : entry;
}

// The fields of a record. A field of an unnamed union or struct type, as
// sxml_atomic_datum's datum_details, lists that record's fields as its
// members: Clang declares the record just before the field.
function describeFields(record) {
  const inner = record.inner ?? [];
  return inner.flatMap((child, index) => {
    if (child.kind !== 'FieldDecl') return [];
    const field = describeField(child);
    const previous = inner[index - 1];
    if (/^(union|struct) \(unnamed/.test(field.type) && previous?.kind === 'RecordDecl') {
      field.members = describeFields(previous);
    }
    return [field];
  });
}

// Track current file across top-level declarations (Clang omits loc.file when unchanged).
const lowerPrefix = prefix.toLowerCase();
const upperPrefix = prefix.toUpperCase();
const headerDecls = [];
let currentFile = null;
for (const node of root.inner ?? []) {
  const file = locationFile(node.loc);
  if (file) currentFile = file;
  if (currentFile !== headerPath) continue;
  const name = node.name ?? '';
  if (name.toLowerCase().startsWith(lowerPrefix)) {
    headerDecls.push(node);
  }
}

function recordOf(typedefNode) {
  let result = null;
  walk(typedefNode, inner => {
    if (result) return;
    const decl = inner.decl ?? inner.ownedTagDecl;
    if (!decl || (decl.kind !== 'RecordDecl' && decl.kind !== 'EnumDecl')) return;
    const found = nodesById.get(decl.id) ?? decl;
    if (found.completeDefinition || found.kind !== 'RecordDecl') {
      result = found;
      return;
    }
    for (const other of nodesById.values()) {
      if (other.kind === 'RecordDecl' && other.name === found.name && other.completeDefinition) {
        result = other;
        return;
      }
    }
    result = found;
  });
  return result;
}

const functionsMap = new Map();
for (const node of headerDecls) {
  if (node.kind !== 'FunctionDecl' || functionsMap.has(node.name)) continue;
  const params = (node.inner ?? [])
    .filter(child => child.kind === 'ParmVarDecl')
    .map(param => ({
      name: param.name ?? '',
      type: portableType(param.type?.qualType ?? ''),
    }));
  const fullType = portableType(node.type?.qualType ?? '');
  const returns = fullType.replace(/\s*\([\s\S]*$/, '');
  functionsMap.set(node.name, { name: node.name, returns, params });
}
const functions = [...functionsMap.values()].sort((a, b) => (a.name < b.name ? -1 : 1));

const typesMap = new Map();
const enumConstantNames = new Set();
for (const node of headerDecls) {
  if (node.kind !== 'TypedefDecl') continue;
  const qualType = portableType(node.type?.qualType ?? '');
  const record = recordOf(node);
  let entry;
  if (record && record.kind === 'RecordDecl') {
    const fields = describeFields(record);
    entry = {
      name: node.name,
      kind: record.completeDefinition ? record.tagUsed : 'opaque',
      fields,
    };
  } else if (record && record.kind === 'EnumDecl' && qualType.startsWith('enum')) {
    const constants = (record.inner ?? [])
      .filter(child => child.kind === 'EnumConstantDecl')
      .map(constant => {
        enumConstantNames.add(constant.name);
        return constant.name;
      });
    entry = { name: node.name, kind: 'enum', constants };
  } else {
    entry = { name: node.name, kind: 'alias', type: qualType };
  }
  typesMap.set(node.name, entry);
}
// A struct this header defines for a typedef another header declares, as
// xdm.h defines status.h's sxml_sequence.
const typedefNames = new Set([...nodesById.values()].filter(node => node.kind === 'TypedefDecl').map(node => node.name));
for (const node of headerDecls) {
  if (node.kind !== 'RecordDecl' || !node.completeDefinition || typesMap.has(node.name) || !typedefNames.has(node.name)) continue;
  const fields = describeFields(node);
  typesMap.set(node.name, { name: node.name, kind: node.tagUsed, fields });
}
const types = [...typesMap.values()].sort((a, b) => (a.name < b.name ? -1 : 1));

// Also collect enum constants from any enum defined in this header whose name starts with upperPrefix.
for (const node of headerDecls) {
  if (node.kind === 'EnumDecl') {
    for (const child of node.inner ?? []) {
      if (child.kind === 'EnumConstantDecl' && (child.name ?? '').startsWith(upperPrefix)) {
        enumConstantNames.add(child.name);
      }
    }
  }
}

const constantValues = evaluateExpressions([...enumConstantNames].sort(), NATIVE);
const constants = Object.entries(constantValues)
  .map(([name, value]) => ({ name, value }))
  .sort((a, b) => (a.name < b.name ? -1 : 1));

if (withLayouts) {
  const records = types.filter(entry => entry.kind === 'struct' || entry.kind === 'union');
  const expressions = records.flatMap(entry => [
    `sizeof(${entry.name})`,
    `_Alignof(${entry.name})`,
    ...entry.fields
      .filter(field => field.name.length > 0)
      .flatMap(field => [
        `offsetof(${entry.name}, ${field.name})`,
        `sizeof(((${entry.name} *)0)->${field.name})`,
      ]),
  ]);
  const perTarget = {};
  for (const [arch, target] of Object.entries(LAYOUTS)) {
    perTarget[arch] = evaluateExpressions(expressions, target);
  }
  for (const entry of records) {
    entry.layout = {};
    for (const arch of Object.keys(LAYOUTS)) {
      const vals = perTarget[arch];
      const offsets = {};
      const sizes = {};
      for (const field of entry.fields) {
        if (field.name.length > 0) {
          offsets[field.name] = vals[`offsetof(${entry.name}, ${field.name})`];
          sizes[field.name] = vals[`sizeof(((${entry.name} *)0)->${field.name})`];
        }
      }
      entry.layout[arch] = {
        size: vals[`sizeof(${entry.name})`],
        align: vals[`_Alignof(${entry.name})`],
        offsets,
        sizes,
      };
    }
  }
}

const description = {
  format: FORMAT,
  header: headerArg,
  ...(withLayouts ? { targets: Object.keys(LAYOUTS) } : {}),
  functions,
  types,
  constants,
};

process.stdout.write(`${JSON.stringify(description, null, 2)}\n`);
