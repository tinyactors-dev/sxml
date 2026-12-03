import { execFileSync } from 'node:child_process';
import { closeSync, mkdtempSync, openSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import assert from 'node:assert/strict';

const [build, site, moduleOut] = process.argv.slice(2);
if (!build || !site) throw new Error('Usage: node audit.mjs BUILT_SITE SITE_ORIGIN [OUTPUT.mjs]');
const dist = resolve(build);
const origin = new URL(site).origin;
const here = fileURLToPath(new URL('.', import.meta.url));
const sxml = process.env.SXML || 'sxml';
const temp = mkdtempSync(join(tmpdir(), 'sxml-page-keys-'));

function evaluate(file, ...args) {
  const output = join(temp, 'result.json');
  const fd = openSync(output, 'w');
  try {
    execFileSync(sxml, ['xquery', ...args, join(here, file)], {stdio: ['ignore', fd, 'inherit']});
  } finally {
    closeSync(fd);
  }
  return readFileSync(output, 'utf8');
}
function query(file, ...args) {
  return JSON.parse(evaluate(file, ...args));
}
function save(name, value) {
  writeFileSync(join(temp, name), JSON.stringify(value));
}
function inventory(dir, parts = []) {
  const result = [];
  for (const f of readdirSync(dir, { withFileTypes: true })) {
    const path = [...parts, f.name];
    if (f.isDirectory()) result.push(...inventory(join(dir, f.name), path));
    else if (f.isFile()) result.push({ file: join(dir, f.name), path: '/' + path.map(encodeURIComponent).join('/') });
  }
  return result;
}
function pageKey(url) {
  return url.origin + url.pathname;
}
async function audit() {
  const urls = query('sitemap.xq', '--context-item=' + join(dist, 'sitemap.xml'));
  const keys = new Set();
  for (const loc of urls) {
    const url = new URL(loc);
    if (url.origin !== origin) throw new Error('Unexpected origin in sitemap: ' + loc);
    keys.add(pageKey(url));
  }
  save('keys.json', [...keys]);
  const generated = evaluate('emit-checker.xq', '--method=text', '--param=dir=' + temp);
  const modulePath = join(temp, 'checker.mjs');
  writeFileSync(modulePath, generated);
  const {checkLink} = await import(pathToFileURL(modulePath));
  const files = inventory(dist).sort((a, b) => a.path < b.path ? -1 : a.path > b.path ? 1 : 0);
  const knownAssets = new Set(files.filter(f => !f.path.endsWith('.html')).map(f => origin + f.path));
  const html = files.filter(f => f.path.endsWith('.html'));
  const sourceKeys = new Set();
  const missing = [], invalid = [], batches = [];
  let checked = 0;
  for (const {file, path} of html) {
    // VitePress clean-URL builds store /a at /a.html and /b/ at /b/index.html.
    const clean = path.endsWith('/index.html') ? path.slice(0, -10) : path.slice(0, -5);
    const source = keys.has(origin + clean) ? origin + clean : origin + path;
    sourceKeys.add(source);
    const page = query('links.xq', '--param=input=' + file);
    let base = new URL(source);
    if (page.base !== null) {
      const proposed = URL.parse(page.base, base);
      if (proposed && !['data:', 'javascript:'].includes(proposed.protocol)) base = proposed;
    }
    const links = [];
    for (const {href, at} of page.links) {
      const url = URL.parse(href, base);
      if (!url) {
        invalid.push({source, at, href});
        continue;
      }
      if (!['http:', 'https:'].includes(url.protocol) || url.origin !== origin) continue;
      const target = pageKey(url);
      if (target === source || (knownAssets.has(target) && !keys.has(target))) continue;
      checked++;
      links.push({at, href, target});
      const diagnostic = checkLink(source, at, href, target);
      if (diagnostic) missing.push(diagnostic);
    }
    const batch = batches.length + '.json';
    save(batch, {source, links});
    batches.push(batch);
  }
  save('batches.json', batches);
  const reference = query('check.xq', '--param=dir=' + temp);
  assert.deepStrictEqual(reference, missing);
  if (moduleOut) writeFileSync(moduleOut, generated);
  const unreadPages = [...keys].filter(k => !sourceKeys.has(k));
  return {sitemapPages: keys.size, htmlSources: html.length, internalPageLinks: checked,
          missing, invalid, unreadPages};
}

try {
  const report = await audit();
  console.log(JSON.stringify(report, null, 2));
  if (report.missing.length || report.invalid.length || report.unreadPages.length) process.exitCode = 1;
} finally {
  rmSync(temp, {recursive: true, force: true});
}
