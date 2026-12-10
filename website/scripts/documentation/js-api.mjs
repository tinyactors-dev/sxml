import { join, relative } from 'node:path'
import ts from 'typescript'

const sourceDirectory = 'bindings/javascript/src'

function excluded(node) {
  return node.modifiers?.some(modifier => modifier.kind === ts.SyntaxKind.PrivateKeyword ||
    modifier.kind === ts.SyntaxKind.ProtectedKeyword)
    || ts.getJSDocTags(node).some(tag => tag.tagName.text === 'internal')
}

function documentation(checker, node, symbol) {
  const text = symbol ? ts.displayPartsToString(symbol.getDocumentationComment(checker)) : ''
  if (text) return text
  return ts.getJSDocCommentsAndTags(node).map(note => typeof note.comment === 'string' ? note.comment : '').filter(Boolean).join('\n\n')
}

function signature(node, source) {
  if (ts.isClassDeclaration(node)) {
    const heritage = node.heritageClauses?.map(clause => clause.getText(source)).join(' ')
    return 'class ' + node.name.text + (heritage ? ' ' + heritage : '')
  }
  const end = node.body?.getStart(source) ?? node.initializer?.getStart(source)
  return (end === undefined ? node.getText(source) : source.text.slice(node.getStart(source), end))
    .replace(/^export\s+/, '').replace(/\s*=\s*$/, '').trim()
}

export function readJavaScript(root, typeDirectory) {
  const entry = join(root, sourceDirectory, 'index.ts')
  const sources = ['generated.ts', 'index.ts', 'linker.ts', 'stream.ts', 'wasi.ts'].map(name => join(root, sourceDirectory, name))
  const program = ts.createProgram(sources, {
    target: ts.ScriptTarget.ES2022,
    module: ts.ModuleKind.NodeNext,
    moduleResolution: ts.ModuleResolutionKind.NodeNext,
    declaration: true,
    emitDeclarationOnly: true,
    declarationMap: false,
    noEmitOnError: true,
    stripInternal: true,
    rewriteRelativeImportExtensions: true,
    outDir: typeDirectory,
    rootDir: join(root, sourceDirectory),
    types: ['node'],
    typeRoots: [join(root, 'website/node_modules/@types')],
    strict: true,
    noUncheckedIndexedAccess: true,
    skipLibCheck: true,
  })
  const checker = program.getTypeChecker()
  const exports = checker.getExportsOfModule(checker.getSymbolAtLocation(program.getSourceFile(entry)))
  const symbols = []
  function add(name, node, kind, owner, symbol, overloads = []) {
    const source = node.getSourceFile()
    const file = relative(root, source.fileName)
    symbols.push({
      name, owner, kind, file,
      line: source.getLineAndCharacterOfPosition(node.getStart(source)).line + 1,
      lastLine: source.getLineAndCharacterOfPosition(
        overloads.at(-1)?.end ?? node.body?.getStart(source) ?? node.end,
      ).line + 1,
      signature: (overloads.length ? overloads : [node]).map(declaration => signature(declaration, source)).join('\n'),
      prose: documentation(checker, node, symbol),
    })
  }
  for (const exported of exports) {
    const symbol = exported.flags & ts.SymbolFlags.Alias ? checker.getAliasedSymbol(exported) : exported
    const node = symbol.declarations?.[0]
    if (!node || excluded(node)) throw new Error('Public TypeScript export without a reference declaration: ' + exported.name)
    const isClass = ts.isClassDeclaration(node)
    const kind = isClass ? 'class' : ts.isFunctionDeclaration(node) ? 'function' : 'type'
    add(exported.name, node, kind, undefined, symbol)
    if (node.members) {
      const seen = new Set()
      for (const member of node.members) {
        if (excluded(member)) continue
        const short = member.name?.getText() ?? (ts.isConstructorDeclaration(member) ? 'constructor' : undefined)
        if (!short || seen.has(short)) continue
        seen.add(short)
        const overloads = ts.isMethodDeclaration(member) && !member.body
          ? node.members.filter(candidate => ts.isMethodDeclaration(candidate) && !candidate.body &&
            candidate.name.getText() === short && !excluded(candidate))
          : []
        add(exported.name + '.' + short, member, ts.isMethodDeclaration(member) || ts.isConstructorDeclaration(member)
          ? 'method' : 'property', exported.name, member.name && checker.getSymbolAtLocation(member.name), overloads)
      }
    }
  }
  const result = program.emit()
  if (result.emitSkipped) {
    throw new Error(ts.formatDiagnostics([...ts.getPreEmitDiagnostics(program), ...result.diagnostics], {
      getCurrentDirectory: () => root, getCanonicalFileName: filename => filename, getNewLine: () => '\n',
    }))
  }
  return symbols
}
