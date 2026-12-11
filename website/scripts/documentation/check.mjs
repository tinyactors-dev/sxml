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
  }
}
for (const entry of Object.values(api('cli').commands)) {
  for (const option of entry.options) checkAnchor(entry.url + '#option-' + option.name)
}
for (const directory of ['guide', 'reference/c', 'reference/javascript', 'reference/swift', 'reference/kotlin', 'reference/cli', 'reference/architecture']) {
  for (const file of readdirSync(join(site, directory)).filter(name => name.endsWith('.html'))) {
    const route = '/' + directory + '/' + (file === 'index.html' ? '' : file.slice(0, -5))
    const content = page(route).split('<div class="vp-doc')[1]?.split('<!--after-content-->')[0] ?? page(route)
    for (const match of content.matchAll(/href="(\/(?:guide\/|reference\/|api\/)[^"]*)"/g)) {
      const href = match[1]
      if (!linkExists(href)) throw new Error('Missing built page or download ' + href + ' on ' + route)
      if (href.includes('#') && /^\/(?:guide\/|reference\/(?:c|cli|javascript|swift|kotlin)\/)/.test(href)) checkAnchor(href)
    }
  }
}
console.log('Verified API entry anchors, source URLs, CLI options and guide links')
