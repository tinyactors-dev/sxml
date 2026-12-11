import { readFileSync } from 'node:fs'
import { defineConfig, type DefaultTheme } from 'vitepress'
import { glossaryPlugin } from './glossary.mjs'

// Share the listing grammars with code blocks in the book and reference.
const customGrammars = ['ixml', 'xquery'].map(name =>
  JSON.parse(readFileSync(new URL(`./theme/grammars/${name}.json`, import.meta.url), 'utf8')),
)

const referenceSidebar = JSON.parse(
  readFileSync(new URL('../reference/sidebar.json', import.meta.url), 'utf8'),
) as DefaultTheme.SidebarItem[]
function readLanguageSidebar(language: string): DefaultTheme.SidebarItem[] {
  return JSON.parse(readFileSync(
    new URL(`../reference/${language}-reference/sidebar.json`, import.meta.url), 'utf8',
  ))
}

const languageSections: DefaultTheme.SidebarItem[] = [
  { text: 'XPath 4.0', collapsed: true, items: readLanguageSidebar('xpath') },
  { text: 'XSLT 4.0', collapsed: true, items: readLanguageSidebar('xslt') },
]
// Put the generated language topics after the index and other guides.
const [referenceIndex, languageGuides, ...functionSections] = referenceSidebar
const architecture = { text: "Architecture", link: "/reference/architecture/" }
const docsSidebars = JSON.parse(readFileSync(new URL("../guide/sidebar.json", import.meta.url), "utf8")) as Record<string, DefaultTheme.SidebarItem[]>
const bookSidebar = JSON.parse(
  readFileSync(new URL('../book/sidebar.json', import.meta.url), 'utf8'),
) as DefaultTheme.SidebarItem[]

const siteCommit = process.env.SXML_SITE_COMMIT
const siteBuiltAt = process.env.SXML_SITE_BUILT_AT
const siteBuildFooter =
  siteCommit && /^[0-9a-f]{40}$/.test(siteCommit) &&
  siteBuiltAt && /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z$/.test(siteBuiltAt)
    ? `<br>Documentation built from <a href="https://github.com/tinyactors-dev/sxml/commit/${siteCommit}"><code>${siteCommit.slice(0, 12)}</code></a>` +
      (process.env.SXML_SITE_DIRTY === 'true' ? ' with local changes' : '') +
      ` on <time datetime="${siteBuiltAt}">${siteBuiltAt}</time>.`
    : ''

// The version the page shows is the library's, read from
// include/sxml/version.h at build time, so it is never typed twice.
function sxmlVersion(): string {
  const header = readFileSync(new URL('../../include/sxml/version.h', import.meta.url), 'utf8')
  const part = (name: string): string => {
    const match = header.match(new RegExp(`^#define SXML_VERSION_${name} (\\d+)$`, 'm'))
    if (match === null) {
      throw new Error(`include/sxml/version.h has no SXML_VERSION_${name}`)
    }
    return match[1]
  }
  return `${part('MAJOR')}.${part('MINOR')}.${part('PATCH')}`
}

// The site serves the landing page, function reference, and generated book.
export default defineConfig({
  title: 'sxml',
  description:
    'An XML toolchain in portable C: XML and HTML parsing, XPath 4.0, XQuery 4.0, XSLT 4.0 and XSD 1.1 from one small library with no dependencies.',
  lang: 'en',
  cleanUrls: true,
  vite: {
    worker: {
      format: 'es',
      // Match the page bundle so shared sxml assets are emitted once.
      rollupOptions: { output: { assetFileNames: 'assets/[name].[hash][extname]' } },
    },
  },
  markdown: {
    languages: customGrammars,
    config: markdown => glossaryPlugin(markdown, JSON.parse(
      readFileSync(new URL("../guide/glossary-data.json", import.meta.url), "utf8"),
    )),
  },
  // The reference's data files are static files in public/, not pages.
  ignoreDeadLinks: [
    /^\/api\//,
    /^\/playground\/kubernetes-ci\.xml$/,
    /^\/llms\.txt$/,
    /^\/reference\/functions\.(xml|xsd)$/,
    /^\/book\/assets\/loan(?:-one-off)?\.xlsx$/,
  ],
  // The pipeline example's files (pipeline/AGENTS.md among them) are data, not pages.
  srcExclude: ['pipeline/**', 'public/api/**'],
  outDir: '../build/site',
  cacheDir: '../build/site-cache',
  head: [
    ['link', { rel: 'icon', type: 'image/svg+xml', href: '/favicon.svg' }],
    ['link', { rel: 'preload', href: '/fonts/Newsreader-400.woff2', as: 'font', type: 'font/woff2', crossorigin: '' }],
    ['link', { rel: 'preload', href: '/fonts/IBMPlexSans-400.woff2', as: 'font', type: 'font/woff2', crossorigin: '' }],
    ['meta', { property: 'og:title', content: 'sxml: XML, XPath, XQuery, XSLT and XSD in portable C' }],
    ['meta', { property: 'og:url', content: 'https://sxml.tinyactors.dev/' }],
  ],
  themeConfig: {
    sxmlVersion: sxmlVersion(),
    logo: undefined,
    siteTitle: 'sxml',
    nav: [
      { text: "Guide", link: "/guide/", activeMatch: "^/guide/" },
      { text: 'Playground', link: '/playground/', activeMatch: '^/playground/' },
      { text: 'Reference', link: '/reference/', activeMatch: '^/reference/' },
      { text: 'Book', link: '/book/', activeMatch: '^/book/' },
    ],
    sidebar: {
      "/guide/": docsSidebars.guide,
      "/reference/c/": docsSidebars.c,
      "/reference/javascript/": docsSidebars.javascript,
      "/reference/swift/": docsSidebars.swift,
      "/reference/kotlin/": docsSidebars.kotlin,
      "/reference/cli/": docsSidebars.cli,
      '/reference/xsd-reference/': readLanguageSidebar('xsd'),
      '/reference/': [
        referenceIndex,
        architecture,
        { text: "CLI", link: "/reference/cli/" },
        { text: "C API", link: "/reference/c/" },
        { text: "JavaScript API", link: "/reference/javascript/" },
        { text: "Swift API", link: "/reference/swift/" },
        { text: "Kotlin API", link: "/reference/kotlin/" },
        languageGuides,
        ...languageSections,
        ...functionSections,
      ],
      '/book/': bookSidebar,
    },
    search: { provider: 'local' },
    socialLinks: [{ icon: 'github', link: 'https://github.com/tinyactors-dev/sxml' }],
    footer: {
      message: 'Released under the MIT License.',
      copyright: 'sxml is a <a href="https://tinyactors.dev">tinyactors</a> project.' + siteBuildFooter,
    },
  },
})
