printf '%s\n' '<jobs><job name="build" status="queued"/><job name="test" status="done"/></jobs>' |
  sxml xpath --context-item=- '/jobs/job[@status = "queued"]/@name ! string()'
