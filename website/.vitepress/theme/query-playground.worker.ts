import { load } from '@tinyactors/sxml'
import type { ExerciseRuntime } from './book-exercise-runtime'

import type { ViewerResult } from './result-data'

const resultLimit = 1_500_000
let engine: ReturnType<typeof load> | undefined
let processor: ReturnType<Awaited<ReturnType<typeof load>>['createProcessor']> | undefined
let context: ReturnType<NonNullable<typeof processor>['parse']> | undefined

self.onmessage = async ({ data }: MessageEvent<{
  program: string; runtime?: ExerciseRuntime; xml?: string; variables?: Record<string, string>; textOutput?: boolean
}>) => {
  try {
    if (data.runtime) engine ??= load(data.runtime)
    if (!engine) throw new Error('The XQuery engine did not start.')
    processor ??= (await engine).createProcessor()
    if (data.xml !== undefined) context = processor.parse(data.xml)
    if (!context) throw new Error('The dataset did not load.')
    const query = processor.compileQuery(data.program)
    try {
      const value = query.evaluate({ context, variables: data.variables })
      try {
        if (data.textOutput) {
          const text = value.serialize({ method: 'text' })
          const raw = text.slice(0, resultLimit)
          const result: ViewerResult = {
            raw, truncated: text.length > resultLimit,
            documents: [{ name: 'handoff.md', text: raw, language: 'text' }],
          }
          self.postMessage({ ready: true, result })
          return
        }
        let json: string | undefined
        try {
          json = value.serialize({ method: 'json' })
        } catch {
          // XML nodes and multi-item XDM sequences can still be shown as text.
        }
        if (json !== undefined && json.length <= resultLimit) {
          const structured: unknown = JSON.parse(json)
          if (structured !== null && typeof structured === 'object') {
            self.postMessage({ ready: true, result: { raw: json, structured } satisfies ViewerResult })
            return
          }
        }
        const raw = json !== undefined && json.length > resultLimit ? json
          : value.serialize({ method: 'adaptive', indent: true })
        const truncated = raw.length > resultLimit
        const result: ViewerResult = { raw: raw.slice(0, resultLimit), truncated }
        if (!truncated && /^\s*<[A-Za-z_]/.test(raw)) {
          result.documents = [{ name: 'result.xml', text: raw, language: 'xml' }]
        }
        self.postMessage({ ready: true, result })
      } finally {
        value.dispose()
      }
    } finally {
      query.dispose()
    }
  } catch (problem) {
    if (!context) engine = undefined
    self.postMessage({ ready: !!context, error: problem instanceof Error ? problem.message : String(problem) })
  }
}
