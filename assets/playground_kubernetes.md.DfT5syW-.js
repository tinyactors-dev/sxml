import{d as Y,v as ee,x as te,o as r,c as n,j as a,t as c,k as m,F as D,B as M,n as se,a3 as ae,an as re,e as v,Z as B,a0 as L,E as N,b as ne,w as ie,p as g,G as oe,h as E,g as le,_ as ue,a2 as V}from"./chunks/framework.BQHtOixh.js";import{C as de,e as ce}from"./chunks/theme.tRuVyy8l.js";import{R as pe}from"./chunks/ResultViewer.WHtxR3WM.js";import"./chunks/ResultSource.BG3LlMLi.js";const k=`declare variable $baseline as xs:string external;
declare variable $run as xs:string external;

`,$=[{label:"New failures",description:"Find failures in the selected run and look up what happened to those tests in the baseline.",query:k+`array {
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
}`},{label:"Did it recur?",description:"Take the failures in the selected run and check how often those tests passed, failed, or were skipped in the whole sample.",query:k+`array {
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
}`},{label:"Largest slowdowns",description:"Compare tests that passed in both runs and return the largest increases in reported duration.",query:k+`array {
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
}`},{label:"Skipped or absent",description:"Find skipped test cases and report absent cases separately. Starts with the first 30 for a shorter table.",query:k+`array {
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
}`},{label:"Inspect the XML",description:"Read the selected run’s failed case elements and the corresponding test names.",query:k+`<failures run="{$run}">{
  for $case in /ci/run[@id = $run]/case[@status = "failed"]
  let $test := /ci/tests/test[@id = $case/@test]
  return <test name="{$test/@name}">{$case}</test>
}</failures>`},{label:"Summarize for an agent",textOutput:!0,description:"Generate a Markdown handoff with the selected failures and a link to the original XML.",query:k+`declare option output:method "text";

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
), codepoints-to-string(10))`},{label:"Discover the data",description:"List the XML paths you can start a query with. Counts and examples come from all twelve reports.",query:`declare function local:paths($nodes as element()*, $parent as xs:string) as map(*)* {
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

array { local:paths(/*, "") }`},{label:"Run–test graph",view:"graph",description:"Connect each run to the tests that failed at least once. Red edges mark failures. Select a test to compare its outcomes, or select a run to open its report.",query:`let $tests := /ci/tests/test[@id = /ci/run/case[@status = "failed"]/@test]
return map {
  "type": "Graph",
  "nodes": array {
    for $run in /ci/run
    return map {
      "id": "run-" || $run/@id,
      "label": replace(substring($run/@finished, 6, 11), "T", " "),
      "group": "CI runs",
      "Run": string($run/@id)
    },
    for $test in $tests
    let $name := substring-after($test/@name, "[It] ")
    return map {
      "id": "test-" || $test/@id,
      "label": $name,
      "caption": tokenize(substring-after($name, "] "), " ")[1],
      "group": "Tests with failures"
    }
  },
  "edges": array {
    for $run in /ci/run
    for $case in $run/case[@test = $tests/@id]
    return map {
      "source": "run-" || $run/@id,
      "target": "test-" || $case/@test,
      "label": string($case/@status),
      "alert": $case/@status = "failed"
    }
  }
}`},{label:"Pass counts by run",view:"chart",description:"Plot the number of passing tests in each sampled run. The x-axis is the sample order. Select a point to see its run ID and report.",query:`array {
  for $run at $index in /ci/run
  return map {
    "x": $index,
    "y": count($run/case[@status = "passed"]),
    "label": string($run/@finished),
    "Run": string($run/@id)
  }
}`}],p=[{id:"2115280312073195520",finished:"2026-10-28T03:55:33Z",passed:1221,failed:0,skipped:2008},{id:"2115291637620936704",finished:"2026-10-28T04:33:48Z",passed:1221,failed:0,skipped:2008},{id:"2115301199207993344",finished:"2026-10-28T05:13:54Z",passed:1221,failed:0,skipped:2008},{id:"2115311265822806016",finished:"2026-10-28T05:57:38Z",passed:1220,failed:1,skipped:2008},{id:"2115322341104816128",finished:"2026-10-28T06:35:04Z",passed:1221,failed:0,skipped:2008},{id:"2115331650761003008",finished:"2026-10-28T07:12:51Z",passed:1221,failed:0,skipped:2008},{id:"2115341213254029312",finished:"2026-10-28T07:48:55Z",passed:1221,failed:0,skipped:2008},{id:"2115455467596550144",finished:"2026-10-28T15:24:44Z",passed:1221,failed:0,skipped:2008},{id:"2115465080924540928",finished:"2026-10-28T16:09:35Z",passed:1221,failed:0,skipped:2008},{id:"2115476356442624000",finished:"2026-10-28T16:51:55Z",passed:1221,failed:0,skipped:2008},{id:"2115486926004817920",finished:"2026-10-28T17:31:45Z",passed:1221,failed:0,skipped:2008},{id:"2115496991717855232",finished:"2026-10-28T18:09:00Z",passed:1223,failed:1,skipped:2005}],fe={class:"ci-workspace","aria-label":"Kubernetes CI playground"},he={class:"run-strip","aria-label":"Kubernetes CI run history"},me={class:"run-heading"},ge={class:"run-list"},$e=["aria-pressed","aria-label","onClick"],be=["datetime"],ye={class:"baseline"},ve=["value"],ke={class:"report-links"},_e=["href"],we=["href"],Te=["href"],Ce={class:"ci-presets",role:"group","aria-label":"CI query examples"},qe=["aria-pressed","onClick"],xe={class:"ci-grid"},Re={class:"ci-editor"},Ie=["onKeydown"],Se={class:"ci-controls"},Pe=["disabled"],Ke={key:0,class:"failed",role:"alert"},De={class:"ci-output"},Me={key:0,class:"ci-state",role:"status"},Ee={key:1,class:"ci-state",role:"status"},Ze={key:2,class:"ci-state",role:"status"},Ae={key:0},Be=["href"],Le=Y({__name:"KubernetesPlayground",setup(U){const _=g("2115311265822806016"),o=g("2115301199207993344"),b=g(0),y=g($[0].query),u=oe(),f=g(!1),l=g(""),x=g(!1);let i,R=!1,T,I;const j=new Intl.DateTimeFormat("en-GB",{month:"short",day:"numeric",hour:"2-digit",minute:"2-digit",timeZone:"UTC"}),S=e=>j.format(new Date(e.finished)),P=e=>"https://storage.googleapis.com/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce/"+e+"/artifacts/junit_01.xml",X=e=>"https://prow.k8s.io/view/gs/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce/"+e,Z=e=>typeof e.Run=="string"&&p.some(s=>s.id===e.Run)?P(e.Run):void 0,F=E(()=>{var e;return Array.isArray((e=u.value)==null?void 0:e.structured)&&u.value.structured.length===0}),C=E(()=>p.find(e=>e.id===_.value)),A=E(()=>p.find(e=>e.id===o.value));function h(){clearTimeout(T),i==null||i.terminate(),i=void 0,R=!1,f.value=!1}function z(){h(),l.value="Query stopped."}function O(){if(i)return i;const e=new Worker(new URL("/assets/query-playground.worker-CbSbXFpu.js",import.meta.url),{type:"module"});return i=e,e.onmessage=({data:s})=>{i===e&&(clearTimeout(T),f.value=!1,R=s.ready,l.value=s.error??"",s.result&&(u.value=s.result))},e.onerror=()=>{i===e&&(h(),l.value="The query worker stopped. Run the query again to restart it.")},e}function J(){return I??(I=fetch(le("/playground/kubernetes-ci.xml")).then(e=>{if(!e.ok)throw new Error("Could not load the Kubernetes reports.");return e.text()}).catch(e=>{throw I=void 0,e})),I}async function K(){if(!y.value.trim())return;const e=O(),s={program:y.value,variables:{baseline:o.value,run:_.value},textOutput:$[b.value].textOutput===!0};clearTimeout(T),l.value="",u.value=void 0,x.value=!1,f.value=!0,T=setTimeout(()=>{i===e&&(h(),l.value="This query took too long. Try one of the prepared queries or select a smaller result.")},2e4);try{if(R)e.postMessage(s);else{const[d,t]=await Promise.all([ce(),J()]);i===e&&e.postMessage({...s,runtime:d,xml:t})}}catch(d){if(i!==e)return;h(),l.value=d instanceof Error?d.message:String(d)}}function w(){f.value&&h(),K()}function W(e){b.value=e,y.value=$[e].query,w()}function G(e){_.value=p[e].id,o.value=p[Math.max(e-1,0)].id,w()}function Q(){f.value&&h(),u.value=void 0,l.value="",x.value=!0}return ee(()=>{K()}),te(h),(e,s)=>{var d;return r(),n("section",fe,[a("div",he,[a("div",me,[s[2]||(s[2]=a("h2",null,"Run history",-1)),a("span",null,c(m(p).length)+" sampled runs · UTC",1)]),a("ol",ge,[(r(!0),n(D,null,M(m(p),(t,q)=>(r(),n("li",{key:t.id},[a("button",{type:"button",class:"run-card","aria-pressed":_.value===t.id,"aria-label":S(t)+(t.failed?", "+t.failed+" failed":", no failures"),onClick:H=>G(q)},[a("time",{datetime:t.finished},c(S(t)),9,be),a("span",{class:se({failed:t.failed})},c(t.failed?t.failed+" failed":"No failures"),3)],8,$e)]))),128))]),a("div",ye,[s[3]||(s[3]=a("label",{for:"ci-baseline"},"Baseline",-1)),ae(a("select",{id:"ci-baseline","onUpdate:modelValue":s[0]||(s[0]=t=>o.value=t),onChange:w},[(r(!0),n(D,null,M(m(p),t=>(r(),n("option",{key:t.id,value:t.id},c(S(t))+" · "+c(t.failed?"failed":"passed"),9,ve))),128))],544),[[re,o.value]]),a("div",ke,[A.value?(r(),n("a",{key:0,href:P(A.value.id)},"Baseline XML",8,_e)):v("",!0),C.value?(r(),n("a",{key:1,href:P(C.value.id)},"Selected XML",8,we)):v("",!0),C.value?(r(),n("a",{key:2,href:X(C.value.id)},"View run in Prow",8,Te)):v("",!0)])])]),a("div",Ce,[(r(!0),n(D,null,M(m($),(t,q)=>(r(),n("button",{key:t.label,type:"button","aria-pressed":b.value===q,onClick:H=>W(q)},c(t.label),9,qe))),128))]),a("div",xe,[a("div",Re,[s[5]||(s[5]=a("h2",null,"XQuery",-1)),a("p",null,c(m($)[b.value].description),1),a("div",{onKeydown:[B(L(w,["ctrl","prevent"]),["enter"]),B(L(w,["meta","prevent"]),["enter"])]},[N(de,{"model-value":y.value,rows:17,disabled:!1,label:"Editable CI query",language:"xpath","onUpdate:modelValue":s[1]||(s[1]=t=>{y.value=t,Q()})},null,8,["model-value"])],40,Ie),a("div",Se,[f.value?(r(),n("button",{key:0,type:"button",class:"primary",onClick:z},"Stop")):(r(),n("button",{key:1,type:"button",class:"primary",disabled:!y.value.trim(),onClick:K},"Run query",8,Pe)),s[4]||(s[4]=a("span",null,"Ctrl / ⌘ + Enter",-1))]),l.value?(r(),n("p",Ke,c(l.value),1)):v("",!0)]),a("div",De,[f.value?(r(),n("p",Me,"Running query…")):x.value?(r(),n("p",Ee,"Run your edited query to see its results.")):F.value?(r(),n("p",Ze,"No rows matched for these runs.")):u.value?(r(),ne(pe,{key:3,result:u.value,preferred:m($)[b.value].view??((d=u.value.documents)!=null&&d.length?"source":"table"),title:m($)[b.value].label},{details:ie(({row:t})=>[Z(t)?(r(),n("div",Ae,[s[6]||(s[6]=a("dt",null,"Evidence",-1)),a("dd",null,[a("a",{href:Z(t)},"Open the original JUnit report",8,Be)])])):v("",!0)]),_:1},8,["result","preferred","title"])):v("",!0)])])])}}}),Ve=ue(Le,[["__scopeId","data-v-b77fab21"]]),ze=JSON.parse('{"title":"What failed in Kubernetes CI?","description":"Compare real JUnit reports from Kubernetes and query test failures, skips, and timing changes in your browser.","frontmatter":{"title":"What failed in Kubernetes CI?","aside":false,"sidebar":false,"description":"Compare real JUnit reports from Kubernetes and query test failures, skips, and timing changes in your browser."},"headers":[],"relativePath":"playground/kubernetes.md","filePath":"playground/kubernetes.md"}'),Ne={name:"playground/kubernetes.md"},Oe=Object.assign(Ne,{setup(U){return(_,o)=>(r(),n("div",null,[o[0]||(o[0]=V('<div class="ci-page"><p><a href="/playground/">← Playground</a></p><h1 id="what-failed-in-kubernetes-ci" tabindex="-1">What failed in Kubernetes CI? <a class="header-anchor" href="#what-failed-in-kubernetes-ci" aria-label="Permalink to &quot;What failed in Kubernetes CI?&quot;">​</a></h1><p>A Kubernetes end-to-end job failed a ResourceQuota test. Did the failure persist? Start with <strong>New failures</strong>, then choose <strong>Did it recur?</strong> to see how that test behaved in the other reports. Each run links to its original JUnit XML and the full CI record.</p><p>Choose <strong>Run–test graph</strong> to see which runs connect to the two tests that failed at least once. Red connections mark the failures. <strong>Pass counts by run</strong> plots the number of passing tests in each report.</p></div>',1)),N(Ve),o[1]||(o[1]=V('<h2 id="ask-a-different-question" tabindex="-1">Ask a different question <a class="header-anchor" href="#ask-a-different-question" aria-label="Permalink to &quot;Ask a different question&quot;">​</a></h2><p>Start with <strong>Discover the data</strong> to see which elements and attributes are available across the sample. Copy a path into the editor and select <strong>Run query</strong>. For example, <code>/ci/run/case[@status = &quot;failed&quot;]</code> selects the failed cases across all twelve reports. The <code>@</code> selects an attribute, and the brackets filter the cases by its value.</p><p>Pick a baseline and a run from the history, then edit the query. The two selected IDs are available as <code>$baseline</code> and <code>$run</code>. In the input XML, <code>/ci/run</code> contains the sampled runs, and each <code>case</code> points to a test in <code>/ci/tests/test</code>.</p><p>Try changing <code>25</code> in <strong>Largest slowdowns</strong> to include more tests, or edit the timing query to sort by duration before the change. To see the report data the query works with, start from <strong>Inspect the XML</strong>. <strong>Summarize for an agent</strong> produces a copyable Markdown handoff.</p><p>The sample uses twelve selected reports from the same public Kubernetes job. It retains the outcomes and durations of named tests, including their skip status. It groups test names in a shared catalog and leaves out suite setup and teardown entries. The excerpts are shortened and cluster addresses are masked. The raw report links let you inspect the original records. An absent case and a run without a report are separate from a test that recorded a failure.</p><p><a href="/playground/kubernetes-data">Dataset and reproduction steps</a> · <a href="https://prow.k8s.io/view/gs/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce" target="_blank" rel="noreferrer">Kubernetes CI job history</a> · <a href="/reference/xquery">Query guide</a> · <a href="/playground/visualize">SVG art studio</a></p>',6))]))}});export{ze as __pageData,Oe as default};
