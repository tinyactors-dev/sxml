declare option output:method "json";
array {
  for $run in /ci/run
  return map {
    "id": string($run/@id),
    "finished": string($run/@finished),
    "passed": count($run/case[@status = "passed"]),
    "failed": count($run/case[@status = "failed"]),
    "skipped": count($run/case[@status = "skipped"])
  }
}
