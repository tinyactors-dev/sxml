import { load } from '@tinyactors/sxml'
import wasm from '@tinyactors/sxml/sxml.wasm?url'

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

const baseUri = 'https://book.example/'
const scope = self

scope.onmessage = async ({ data }: MessageEvent<ExerciseRun>) => {
  try {
    const { engine, program, source, method, resources, variables } = data
    if (engine === 'mcp') {
      const { respondLine } = await import(/* @vite-ignore */ data.module!)
      const replies = program.trim().split(/\r?\n/).filter(Boolean).map(respondLine).filter(Boolean)
      scope.postMessage({ output: JSON.stringify(replies, null, 2) })
      return
    }
    const files = new Map(Object.entries(resources).map(([name, text]) => [baseUri + name, text]))
    const sxml = await load({ wasm: await fetch(wasm) })
    const processor = sxml.createProcessor({
      resolver: ({ absoluteUri }) => files.get(absoluteUri),
    })
    const context = source === undefined || engine === 'xsd'
      ? undefined : processor.parse(source, { uri: baseUri + 'input.xml' })
    let output: string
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
    const limit = 260_000
    scope.postMessage({ output: output.length > limit ? output.slice(0, limit) + '\n… (output truncated)' : output })
  } catch (error) {
    scope.postMessage({ error: error instanceof Error ? error.message : String(error) })
  }
}
