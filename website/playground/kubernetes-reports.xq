declare variable $input external;
declare variable $runs external;

declare function local:key($case as element(testcase)) as xs:string {
  string($case/@classname) || "|" || string($case/@name)
};

declare function local:status($case as element(testcase)) as xs:string {
  if ($case/(failure | error)) then "failed"
  else if ($case/skipped) then "skipped"
  else "passed"
};

let $ids := tokenize(normalize-space(unparsed-text($runs)), "\s+")
let $data := array {
  for $id in $ids
  let $path := $input || "/" || $id || "/"
  let $metadata := parse-json(unparsed-text($path || "finished.json"))
  let $cases := doc($path || "junit_01.xml")//testcase[starts-with(@name, "[It] ")]
  return map {
    "id": $id, "outcome": $metadata?result, "cases": $cases,
    "finished": xs:dateTime("1970-01-01T00:00:00Z") +
      xs:dayTimeDuration("PT" || xs:integer($metadata?timestamp) || "S")
  }
}
let $catalog :=
  for $case in $data?*?cases
  group by $key := local:key($case)
  order by $key
  return $case[1]
let $keys := map:merge(
  for $case at $index in $catalog return map:entry(local:key($case), $index),
  map { "duplicates": "reject" }
)
return
  <ci job="ci-kubernetes-e2e-gci-gce">
    <tests>{
      for $case at $index in $catalog
      return <test id="{$index}" name="{$case/@name}" class="{$case/@classname}"/>
    }</tests>
    {
      for $run in $data?*
      let $cases := $run?cases
      return
        if (count($cases) ne count(distinct-values($cases ! local:key(.)))) then
          error((), "Duplicate testcase key in " || $run?id)
        else
          <run id="{$run?id}" outcome="{$run?outcome}" finished="{$run?finished}">
            {
              for $case in $cases
              let $status := local:status($case)
              let $failure := $case/(failure | error)[1]
              let $text := normalize-space(string-join(($failure/@message, $failure/text()), " "))
              return
                <case test="{$keys(local:key($case))}" status="{$status}">
                  {
                    if ($status ne "skipped" and $case/@time castable as xs:decimal)
                    then attribute seconds { $case/@time } else (),
                    if ($failure) then <failure>{substring(replace($text, "(https?://)([0-9]{1,3}\.){3}[0-9]{1,3}", "$1[cluster-address]"), 1, 1800)}</failure> else ()
                  }
                </case>
            }
          </run>
    }
  </ci>
