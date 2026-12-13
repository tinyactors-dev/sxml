import { load } from '@tinyactors/sxml'

const sxml = await load()
const processor = sxml.createProcessor()

try {
  const document = processor.parse(
    '<jobs><job name="build" status="queued"/><job name="test" status="done"/></jobs>',
  )
  const query = processor.compile(
    'array { /jobs/job[@status = $state]/@name ! string() }',
    { variables: ['state'] },
  )
  const result = query.evaluate({ context: document, variables: { state: 'queued' } })
  try {
    console.log(result.serialize({ method: 'json' })) // ["build"]
  } finally {
    result.dispose()
    query.dispose()
    document.dispose()
  }
} finally {
  processor.dispose()
}
