import { load } from '@tinyactors/sxml'
import type { ExerciseRuntime } from './book-exercise-runtime'

export type Exercise = {
  engine: 'xpath' | 'xquery' | 'xslt' | 'xsd' | 'mcp'
  source?: string
  inputXml?: string
  file?: string
  module?: string
  resources?: string[]
  inlineResources?: Record<string, string>
  method?: string
  variables?: Record<string, string>
  program: string
}

export type ExerciseRun = Pick<Exercise, 'engine' | 'method' | 'program' | 'module' | 'variables'> & {
  source?: string
  resources: Record<string, string>
}

export type ExerciseMessage =
  | { kind: 'warm'; runtime: ExerciseRuntime }
  | { kind: 'run'; job: ExerciseRun }

const baseUri = 'https://book.example/'
const scope = self
let runtime: ReturnType<typeof load> | undefined

scope.onmessage = async ({ data }: MessageEvent<ExerciseMessage>) => {
  if (data.kind === 'warm') {
    runtime ??= load(data.runtime)
    void runtime.catch(error => scope.postMessage({
      startupError: error instanceof Error ? error.message : String(error),
    }))
    return
  }
  try {
    const { engine, program, source, method, resources, variables, module } = data.job
    if (engine === 'mcp') {
      const { respondLine } = await import(/* @vite-ignore */ module!)
      const replies = program.trim().split(/\r?\n/).filter(Boolean).map(respondLine).filter(Boolean)
      scope.postMessage({ output: JSON.stringify(replies, null, 2) })
      return
    }
    const files = new Map(Object.entries(resources).map(([name, text]) => [baseUri + name, text]))
    if (!runtime) throw new Error('The sxml runtime is unavailable.')
    const sxml = await runtime
    const processor = sxml.createProcessor({
      resolver: ({ absoluteUri }) => files.get(absoluteUri),
    })
    let output: string
    try {
      const context = source === undefined || engine === 'xsd'
        ? undefined : processor.parse(source, { uri: baseUri + 'input.xml' })
      if (engine === 'xslt') {
        output = processor.compileStylesheet(program, { baseUri }).transform({
          source: context, parameters: variables,
        }).output ?? ''
      } else if (engine === 'xsd') {
        const result = processor.compileSchema({ text: program, uri: baseUri + 'schema.xsd' }, { baseUri }).validate(
          source ?? '', { uri: baseUri + 'input.xml' },
        )
        output = [result.validity, ...result.reports.map(report =>
          `${report.lineNumber}:${report.columnNumber} ${report.code}: ${report.description}`)].join('\n')
      } else if (engine === 'xquery' && !method) {
        output = processor.compileQuery(program, { baseUri }).run({ context, variables })
      } else {
        const value = engine === 'xpath'
          ? processor.evaluate(program, { context, baseUri })
          : processor.compileQuery(program, { baseUri }).evaluate({ context, variables })
        output = value.serialize({ method: method || 'adaptive', indent: method === 'xml' })
      }
    } finally {
      processor.dispose()
    }
    const limit = 260_000
    scope.postMessage({ output: output.length > limit ? output.slice(0, limit) + '\n… (output truncated)' : output })
  } catch (error) {
    scope.postMessage({ error: error instanceof Error ? error.message : String(error) })
  }
}
