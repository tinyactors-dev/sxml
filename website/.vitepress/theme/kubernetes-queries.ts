const comparison = `declare variable $baseline as xs:string external;
declare variable $run as xs:string external;

`

export const ciQueries = [
  {
    label: 'New failures',
    description: 'Find failures in the selected run and look up what happened to those tests in the baseline.',
    query: comparison + `array {
  let $before := /ci/run[@id = $baseline]
  let $after := /ci/run[@id = $run]
  for $case in $after/case[@status = "failed"]
  let $earlier := $before/case[@test = $case/@test]
  where empty($earlier[@status = "failed"])
  let $test := /ci/tests/test[@id = $case/@test]
  return map {
    "Test": replace(string($test/@name), "^\\[It\\] ", ""),
    "Baseline": if ($earlier) then string($earlier/@status) else "absent",
    "Selected": string($case/@status),
    "Evidence": substring(string($case/failure), 1, 160),
    "Run": $run
  }
}`,
  },
  {
    label: 'Did it recur?',
    description: 'Take the failures in the selected run and check how often those tests passed, failed, or were skipped in the whole sample.',
    query: comparison + `array {
  for $case in /ci/run[@id = $run]/case[@status = "failed"]
  let $test := /ci/tests/test[@id = $case/@test]
  let $history := /ci/run/case[@test = $case/@test]
  return map {
    "Test": replace(string($test/@name), "^\\[It\\] ", ""),
    "Passed": count($history[@status = "passed"]),
    "Failed": count($history[@status = "failed"]),
    "Skipped": count($history[@status = "skipped"]),
    "Absent": count(/ci/run) - count($history),
    "Run": $run
  }
}`,
  },
  {
    label: 'Largest slowdowns',
    description: 'Compare tests that passed in both runs and return the largest increases in reported duration.',
    query: comparison + `array {
  let $earlier := map:merge(
    /ci/run[@id = $baseline]/case[@status = "passed"][@seconds]
      ! map:entry(string(@test), xs:decimal(@seconds))
  )
  let $tests := map:merge(/ci/tests/test ! map:entry(string(@id), string(@name)))
  let $ranked :=
    for $case in /ci/run[@id = $run]/case[@status = "passed"][@seconds]
    let $id := string($case/@test)
    let $before := $earlier($id)
    let $after := xs:decimal($case/@seconds)
    let $delta := $after - $before
    where $delta > 0
    order by $delta descending, $id
    return map {
      "Test": replace($tests($id), "^\\[It\\] ", ""),
      "Baseline (s)": round($before, 2),
      "Selected (s)": round($after, 2),
      "Change (s)": round($delta, 2),
      "Run": $run
    }
  return subsequence($ranked, 1, 25)
}`,
  },
  {
    label: 'Skipped or absent',
    description: 'Find skipped test cases and report absent cases separately. Starts with the first 30 for a shorter table.',
    query: comparison + `array {
  let $before := /ci/run[@id = $baseline]
  let $after := /ci/run[@id = $run]
  let $earlier := map:merge($before/case ! map:entry(string(@test), string(@status)))
  let $seen := map:merge($after/case ! map:entry(string(@test), string(@status)))
  let $tests := map:merge(/ci/tests/test ! map:entry(string(@id), string(@name)))
  let $rows := (
    for $case in $before/case[not(map:contains($seen, string(@test)))]
    return map { "Test": $tests(string($case/@test)), "Baseline": string($case/@status), "Selected": "absent", "Run": $run },
    for $case in $after/case[@status = "skipped"]
    return map { "Test": $tests(string($case/@test)), "Baseline": ($earlier(string($case/@test)), "absent")[1], "Selected": "skipped", "Run": $run }
  )
  return subsequence($rows, 1, 30)
}`,
  },
  {
    label: 'Inspect the XML',
    description: 'Read the selected run’s failed case elements and the corresponding test names.',
    query: comparison + `<failures run="{$run}">{
  for $case in /ci/run[@id = $run]/case[@status = "failed"]
  let $test := /ci/tests/test[@id = $case/@test]
  return <test name="{$test/@name}">{$case}</test>
}</failures>`,
  },
  {
    label: 'Summarize for an agent',
    textOutput: true,
    description: 'Generate a Markdown handoff with the selected failures and a link to the original XML.',
    query: comparison + `declare option output:method "text";

let $after := /ci/run[@id = $run]
let $link := "https://storage.googleapis.com/kubernetes-ci-logs/logs/" ||
             /ci/@job || "/" || $run || "/artifacts/junit_01.xml"
return string-join((
  "# Kubernetes CI",
  "Run " || $run || " compared with " || $baseline,
  "",
  count($after/case[@status = "failed"]) || " failed cases in the selected report.",
  for $case in $after/case[@status = "failed"]
  let $test := /ci/tests/test[@id = $case/@test]
  return "- " || $test/@name || " — " || $case/failure,
  "",
  "[Original JUnit report](" || $link || ")"
), codepoints-to-string(10))`,
  },
  {
    label: 'Discover the data',
    description: 'List the XML paths you can start a query with. Counts and examples come from all twelve reports.',
    query: `declare function local:paths($nodes as element()*, $parent as xs:string) as map(*)* {
  for $node in $nodes
  group by $name := name($node)
  order by $name
  let $path := $parent || "/" || $name
  return (
    map {
      "Path": $path,
      "Count": count($node),
      "Example value": substring(normalize-space($node[1]/text()[1]), 1, 72)
    },
    for $attribute in $node/@*
    group by $name := name($attribute)
    order by $name
    return map {
      "Path": $path || "/@" || $name,
      "Count": count($attribute),
      "Example value": substring(string($attribute[1]), 1, 72)
    },
    local:paths($node/*, $path)
  )
};

array { local:paths(/*, "") }`,
  },
]
