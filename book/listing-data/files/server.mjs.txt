import { createInterface } from 'node:readline'
import { respondLine } from './mcp.mjs'

for await (const line of createInterface({ input: process.stdin, crlfDelay: Infinity })) {
  const response = respondLine(line)
  if (response) console.log(JSON.stringify(response))
}
