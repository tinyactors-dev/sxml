import { load } from '@tinyactors/sxml'
import rule from './migration-plan.xq?raw'
import { runMigration, type MigrationFile } from './migration-engine'

let runtime: ReturnType<typeof load> | undefined
let processor: ReturnType<Awaited<ReturnType<typeof load>>['createProcessor']> | undefined

self.onmessage = async ({ data }: MessageEvent<{ wasm?: WebAssembly.Module; files: MigrationFile[] }>) => {
  try {
    if (data.wasm) runtime ??= load({ wasm: data.wasm, collationData: false })
    if (!runtime) throw new Error('SXML did not start.')
    processor ??= (await runtime).createProcessor()
    self.postMessage({ result: runMigration(processor, rule, data.files) })
  } catch (error) {
    if (!processor) runtime = undefined
    self.postMessage({ error: error instanceof Error ? error.message : String(error) })
  }
}
