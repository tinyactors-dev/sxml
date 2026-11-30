import { createInterface } from 'node:readline'
import { calculate, inputs, outputs } from './compiled.js'

const emptyObject = { type: 'object', additionalProperties: false, properties: {} }
const scenarios = {
  ...emptyObject,
  properties: Object.fromEntries(inputs.map(input => [input.key, {
    type: input.step === 1 ? 'integer' : 'number',
    description: input.label,
    minimum: input.minimum,
    maximum: input.maximum,
    default: input.defaultValue,
  }])),
}
const summaryProperties = Object.fromEntries(outputs.map(output => [
  output.key, { type: output.key === 'payoffMonth' ? 'integer' : 'number' },
]))
const tool = {
  name: 'compare_payments',
  description: 'Calculate and compare repayment schedules using the workbook',
  inputSchema: {
    ...emptyObject,
    required: ['scenarios'],
    properties: { scenarios: { type: 'array', minItems: 1, maxItems: 12, items: scenarios } },
  },
  outputSchema: {
    ...emptyObject,
    required: ['results'],
    properties: { results: { type: 'array', items: {
      ...emptyObject,
      required: ['scenario', ...Object.keys(summaryProperties)],
      properties: { scenario: { type: 'integer' }, ...summaryProperties },
    } } },
  },
}

function compare(args) {
  try {
    if (!Array.isArray(args?.scenarios) || !args.scenarios.length || args.scenarios.length > 12 ||
        Object.keys(args).some(key => key !== 'scenarios')) {
      throw new Error('Supply between one and twelve scenarios')
    }
    const results = args.scenarios.map((scenario, index) => ({
      scenario: index + 1, ...calculate(scenario).summary,
    }))
    const structuredContent = { results }
    return { structuredContent, content: [{ type: 'text', text: JSON.stringify(structuredContent) }] }
  } catch (error) {
    return { isError: true, content: [{ type: 'text', text: error.message }] }
  }
}

function respond(request) {
  const envelope = { jsonrpc: '2.0', id: request?.id ?? null }
  if (!request || request.jsonrpc !== '2.0' || typeof request.method !== 'string') {
    return { ...envelope, error: { code: -32600, message: 'Invalid Request' } }
  }
  if (!Object.hasOwn(request, 'id')) return
  const ok = result => ({ ...envelope, result })
  switch (request.method) {
    case 'initialize': {
      const requested = request.params?.protocolVersion
      const protocolVersion = ['2025-03-26', '2025-06-18', '2025-11-25'].includes(requested)
        ? requested : '2025-11-25'
      return ok({ protocolVersion, capabilities: { tools: {} },
        serverInfo: { name: 'compiled-loan-workbook', version: '1.0.0' } })
    }
    case 'ping': return ok({})
    case 'tools/list': return ok({ tools: [tool] })
    case 'tools/call':
      if (request.params?.name === tool.name) return ok(compare(request.params.arguments))
      return { ...envelope, error: { code: -32602, message: 'Unknown tool' } }
    default: return { ...envelope, error: { code: -32601, message: 'Method not found' } }
  }
}

for await (const line of createInterface({ input: process.stdin, crlfDelay: Infinity })) {
  let request
  try {
    request = JSON.parse(line)
  } catch {
    console.log(JSON.stringify({ jsonrpc: '2.0', id: null, error: { code: -32700, message: 'Parse error' } }))
    continue
  }
  const response = respond(request)
  if (response) console.log(JSON.stringify(response))
}
