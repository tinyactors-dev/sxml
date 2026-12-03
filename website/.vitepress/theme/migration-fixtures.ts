export const migrationFixtures = [
  {
    name: 'checkout.ts',
    source: `import * as legacy from "@example/telemetry"

export function checkout(orderId: string) {
  legacy.track("checkout", { orderId })
  return "order placed"
}
`,
    expected: ['  legacy.record("checkout", { orderId })'],
    replacements: 1,
  },
  {
    name: 'jobs.ts',
    source: `import * as metrics from "@example/telemetry"

export function startJob(id: string) {
  metrics.track("job_started", { id })
}

export function preview(metrics: { track: (event: string) => void }) {
  metrics.track("preview")
}
`,
    expected: ['  metrics.record("job_started", { id })', '  metrics.track("preview")'],
    replacements: 1,
  },
  {
    name: 'notes.ts',
    source: `const legacy = { track: (event: string) => event }

export const example = 'legacy.track("checkout")'
export const log = legacy.track("documentation")
`,
    expected: ['export const log = legacy.track("documentation")', 'export const example = \'legacy.track("checkout")\''],
    replacements: 0,
  },
]
