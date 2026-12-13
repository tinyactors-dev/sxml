import { calculate } from './base/compiled.js'

const scenarios = [200, 400].map(extra => {
  const { schedule } = calculate({ monthlyExtra: extra })
  return {
    extra,
    balances: [schedule[0].opening, ...schedule.map(row => row.closing)],
  }
})
process.stdout.write(JSON.stringify(scenarios))
