import { existsSync, readFileSync, readdirSync } from 'node:fs'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'

const site = fileURLToPath(new URL('../../../build/site/', import.meta.url))
const read = file => readFileSync(join(site, file), 'utf8')
const api = name => JSON.parse(read('api/' + name + '.json'))
const seenPages = new Map()
const page = route => {
  if (!seenPages.has(route)) {
    const file = route.endsWith('/') ? route + 'index.html' : route + '.html'
    seenPages.set(route, read(file.slice(1)))
  }
  return seenPages.get(route)
}
function checkAnchor(url) {
  const [route, hash] = url.split('#')
  const html = page(route)
  if (hash && !html.includes('id="' + hash + '"')) throw new Error('Missing built anchor ' + url)
  return html
}
function linkExists(url) {
  const [route] = url.split('#')
  return [route, route + '.html', route.replace(/\/$/, '') + '/index.html']
    .some(file => existsSync(join(site, file)) && !file.endsWith('/'))
}
for (const term of api('glossary')) checkAnchor('/guide/glossary#' + term.id)
for (const [route, terms] of [
  ['/guide/execution', ['xdm', 'flwor', 'static-context']],
  ['/guide/javascript', ['xdm', 'flwor']],
  ['/reference/architecture/', ['xdm']],
]) {
  const html = page(route)
  for (const term of terms) {
    const link = 'class="glossary-trigger" href="/guide/glossary#' + term + '"'
    const occurrences = html.split(link).length - 1
    if (occurrences !== 1) throw new Error('Expected one glossary trigger for ' + term + ' on ' + route)
  }
}
for (const name of ['c', 'javascript', 'swift', 'kotlin']) {
  const { commit, symbols } = api(name)
  for (const entry of symbols) {
    const html = checkAnchor(entry.url)
    if (!html.includes(entry.source) || !entry.source.includes('/blob/' + commit + '/')) {
      throw new Error('Missing source link for ' + entry.name)
    }
    if (name === 'swift') {
      const open = (entry.signature.match(/\(/g) || []).length
      const close = (entry.signature.match(/\)/g) || []).length
      if (open !== close || /[,:]$/.test(entry.signature.trim())) {
        throw new Error('Truncated Swift signature for ' + entry.name + ': ' + entry.signature)
      }
    }
    if ((name === 'swift' || name === 'kotlin') && entry.kind === 'enum' && entry.name !== 'Sxml') {
      const cases = symbols.filter(other => other.owner === entry.name && other.kind === 'case')
      if (cases.length < 2) {
        throw new Error('Missing enum cases for ' + name + ' enum ' + entry.name)
      }
    }
  }
  if (name === 'javascript' && symbols.some(entry => entry.name === 'Processor.serializeWith')) {
    throw new Error('Internal Processor.serializeWith leaked into JavaScript API docs')
  }
}
for (const entry of Object.values(api('cli').commands)) {
  for (const option of entry.options) checkAnchor(entry.url + '#option-' + option.name)
}
const docDirs = ['guide', 'reference/c', 'reference/javascript', 'reference/swift', 'reference/kotlin', 'reference/cli', 'reference/architecture']
const bindingRefDirs = new Set(['reference/javascript', 'reference/swift', 'reference/kotlin'])
for (const directory of docDirs) {
  for (const file of readdirSync(join(site, directory)).filter(name => name.endsWith('.html'))) {
    const route = '/' + directory + '/' + (file === 'index.html' ? '' : file.slice(0, -5))
    const content = page(route).split('<div class="vp-doc')[1]?.split('<!--after-content-->')[0] ?? page(route)
    for (const match of content.matchAll(/href="(\/(?:guide\/|reference\/|api\/)[^"]*)"/g)) {
      const href = match[1]
      if (!linkExists(href)) throw new Error('Missing built page or download ' + href + ' on ' + route)
      if (href.includes('#') && /^\/(?:guide\/|reference\/(?:c|cli|javascript|swift|kotlin)\/)/.test(href)) checkAnchor(href)
    }
    if (route === '/guide/host-header' || route === '/guide/host-spec') continue
    if (content.includes('loadSxml')) {
      throw new Error('Broken symbol name loadSxml found on ' + route)
    }
    if (/&amp;(?:lt|gt);/.test(content)) {
      throw new Error('Double-escaped HTML entity found inside code or prose on ' + route)
    }
    if (bindingRefDirs.has(directory)) {
      const withoutCodeBlocks = content.replace(/<pre[\s\S]*?<\/pre>/g, '')
      if (withoutCodeBlocks.includes('/**') || /@(?:param|return|throws)\s/.test(withoutCodeBlocks)) {
        throw new Error('Raw KDoc/JSDoc leaked into rendered HTML on ' + route)
      }
      if (/Golden file:|\(D\d{3}\)/.test(withoutCodeBlocks)) {
        throw new Error('Internal design note leaked into rendered HTML on ' + route)
      }
    }
  }
}
console.log('Verified API anchors, source URLs, signatures, enum cases, prose hygiene, CLI options and guide links')
