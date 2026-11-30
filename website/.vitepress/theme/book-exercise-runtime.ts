import wasmUrl from '@tinyactors/sxml/sxml.wasm?url'
import collationUrl from '@tinyactors/sxml/allkeys.txt?url'

export type ExerciseRuntime = {
  wasm: WebAssembly.Module
  collationData: ArrayBuffer | false
}

let runtime: Promise<ExerciseRuntime> | undefined

async function compileWasm() {
  const response = await fetch(wasmUrl)
  if (!response.ok) throw new Error(`Could not load the sxml runtime (${response.status}).`)
  const contentType = response.headers.get('content-type')?.split(';')[0].trim()
  if (typeof WebAssembly.compileStreaming === 'function' && contentType === 'application/wasm') {
    return WebAssembly.compileStreaming(response)
  }
  return WebAssembly.compile(await response.arrayBuffer())
}

async function readCollationData() {
  try {
    const response = await fetch(collationUrl)
    if (response.ok) return await response.arrayBuffer()
  } catch {
    // sxml falls back to its built-in collation when these tables are unavailable.
  }
  return false as const
}

export function exerciseRuntime() {
  runtime ??= Promise.all([compileWasm(), readCollationData()]).then(([wasm, collationData]) => ({
    wasm, collationData,
  })).catch(error => {
    runtime = undefined
    throw error
  })
  return runtime
}
