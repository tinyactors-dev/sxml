import ts from 'typescript'
import type { load } from '@tinyactors/sxml'
import type { SourceSpan } from './result-data'

export type MigrationFile = { name: string; source: string }
export type Candidate = {
  line: number
  column: number
  start: number | null
  end: number | null
  action: 'rename' | 'skip'
  callee: string
  evidence: string
  replacement: string
}
type Analysis = { tree: string; invalid: boolean; plan: string; candidates: Candidate[] }
export type MigrationResult = MigrationFile & Analysis & {
  updated: string; diff: string; diffHighlights: Record<number, SourceSpan>; edits: number
}
export type MigrationOutcome = MigrationResult | (MigrationFile & { error: string })

const legacyModule = '@example/telemetry'
const options = { noLib: true, noResolve: true, target: ts.ScriptTarget.ESNext }

function resolveBindings(file: MigrationFile) {
  const script = ts.createSourceFile(file.name, file.source, ts.ScriptTarget.ESNext, true)
  const definitions = ts.createSourceFile('telemetry.d.ts', `declare module "${legacyModule}" {
    export function track(...args: unknown[]): unknown
    export function record(...args: unknown[]): unknown
  }`, ts.ScriptTarget.ESNext, true)
  const sources = new Map([[file.name, script], [definitions.fileName, definitions]])
  const program = ts.createProgram([...sources.keys()], options, {
    getSourceFile: name => sources.get(name),
    getDefaultLibFileName: () => '',
    writeFile: () => {},
    getCurrentDirectory: () => '/',
    getDirectories: () => [],
    fileExists: name => sources.has(name),
    readFile: name => sources.get(name)?.text,
    getCanonicalFileName: name => name,
    useCaseSensitiveFileNames: () => true,
    getNewLine: () => '\n',
  })
  const checker = program.getTypeChecker()
  const diagnostics = [
    ...program.getSyntacticDiagnostics(script),
    ...program.getSemanticDiagnostics(script).filter(diagnostic => [2300, 2440, 2451].includes(diagnostic.code)),
  ]
  if (diagnostics.length) {
    throw new Error(ts.flattenDiagnosticMessageText(diagnostics[0].messageText, '\n'))
  }

  type Binding = {
    start: number; end: number; safe: boolean; receiver: string; bindingLine: number; reason: string
  }
  const bindings: Record<string, Binding> = Object.create(null)
  function visit(node: ts.Node) {
    if (ts.isCallExpression(node) && ts.isPropertyAccessExpression(node.expression) &&
        node.expression.name.getText(script) === 'track') {
      const member = node.expression
      const receiver = member.expression
      const symbol = ts.isIdentifier(receiver) ? checker.getSymbolAtLocation(receiver) : undefined
      const declaration = symbol?.declarations?.[0]
      const clause = declaration && ts.isNamespaceImport(declaration) ? declaration.parent : undefined
      const imported = clause && ts.isImportClause(clause) && ts.isImportDeclaration(clause.parent)
        ? clause.parent.moduleSpecifier : undefined
      const target = imported && ts.isStringLiteral(imported) && imported.text === legacyModule && !clause?.isTypeOnly
      const direct = (node.flags & ts.NodeFlags.OptionalChain) === 0 &&
        (member.flags & ts.NodeFlags.OptionalChain) === 0
      const start = member.name.getStart(script)
      // Tree-sitter counts Unicode code points and uses LF-delimited lines.
      const prefix = file.source.slice(0, start).split('\n')
      const column = Array.from(prefix.at(-1) ?? '').length + 1
      bindings[prefix.length + ':' + column] = {
        start, end: member.name.end, safe: !!target && direct, receiver: receiver.getText(script),
        bindingLine: declaration ? script.getLineAndCharacterOfPosition(declaration.getStart(script)).line + 1 : 0,
        reason: !direct ? 'This optional call is outside the direct-call rule.'
          : declaration && !imported ? 'The receiver resolves to a local declaration.'
            : 'The receiver does not resolve to a namespace import from @example/telemetry.',
      }
    }
    ts.forEachChild(node, visit)
  }
  visit(script)
  return bindings
}

function applyEdits(source: string, candidates: Candidate[]) {
  let updated = source
  let endpoint = source.length
  const edits = candidates.filter(entry => entry.action === 'rename')
    .sort((left, right) => (right.start ?? -1) - (left.start ?? -1))
  for (const { start, end, replacement } of edits) {
    if (start === null || end === null || !Number.isInteger(start) || !Number.isInteger(end) ||
        start < 0 || end > endpoint || source.slice(start, end) !== 'track' || replacement !== 'record') {
      throw new Error('The plan contains a stale or overlapping edit.')
    }
    updated = updated.slice(0, start) + replacement + updated.slice(end)
    endpoint = start
  }
  return { updated, edits: edits.length }
}

function showDiff(name: string, before: string, after: string) {
  const diffHighlights: Record<number, SourceSpan> = {}
  if (before === after) return { diff: '', diffHighlights }
  const oldLines = before.replace(/\n$/, '').split('\n')
  const newLines = after.replace(/\n$/, '').split('\n')
  const hunks: { start: number; end: number }[] = []
  for (const [index, line] of oldLines.entries()) {
    if (line === newLines[index]) continue
    const start = Math.max(0, index - 2)
    const end = Math.min(oldLines.length, index + 3)
    const prior = hunks.at(-1)
    if (prior && start <= prior.end) prior.end = end
    else hunks.push({ start, end })
  }
  let diff = '--- a/' + name + '\n+++ b/' + name + '\n'
  for (const { start, end } of hunks) {
    diff += `@@ -${start + 1},${end - start} +${start + 1},${end - start} @@\n`
    for (let index = start; index < end; index++) {
      if (oldLines[index] === newLines[index]) {
        diff += ' ' + oldLines[index] + '\n'
      } else {
        diff += '-' + oldLines[index] + '\n'
        const addition = '+' + newLines[index]
        diffHighlights[index + 1] = { start: diff.length, end: diff.length + addition.length }
        diff += addition + '\n'
      }
    }
  }
  return { diff, diffHighlights }
}

type Processor = ReturnType<Awaited<ReturnType<typeof load>>['createProcessor']>

export function runMigration(processor: Processor, rule: string, files: MigrationFile[]): MigrationOutcome[] {
  const query = processor.compileQuery(rule)
  try {
    return files.map(file => {
      try {
        const bindings = resolveBindings(file)
        const value = query.evaluate({ variables: { source: file.source, bindings } })
        try {
          const analysis = JSON.parse(value.serialize({ method: 'json' })) as Analysis
          if (analysis.invalid) throw new Error('Tree-sitter found a syntax error.')
          const { updated, edits } = applyEdits(file.source, analysis.candidates)
          return { ...file, ...analysis, updated, edits, ...showDiff(file.name, file.source, updated) }
        } finally {
          value.dispose()
        }
      } catch (problem) {
        return { ...file, error: problem instanceof Error ? problem.message : String(problem) }
      }
    })
  } finally {
    query.dispose()
  }
}
