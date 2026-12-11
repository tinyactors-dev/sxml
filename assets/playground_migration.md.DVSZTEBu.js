import{d as ie,p as $,x as se,o as r,c as s,j as i,F as g,B as C,t as l,a as T,e as _,Z as U,a0 as H,E as G,b as le,n as oe,G as Q,h as u,P as ce,_ as ue,a2 as J}from"./chunks/framework.BQHtOixh.js";import{C as de,e as pe}from"./chunks/theme.tRuVyy8l.js";import{R as me}from"./chunks/ResultViewer.WHtxR3WM.js";import"./chunks/ResultSource.BG3LlMLi.js";const S=[{name:"checkout.ts",source:`import * as legacy from "@example/telemetry"

export function checkout(orderId: string) {
  legacy.track("checkout", { orderId })
  return "order placed"
}
`,expected:['  legacy.record("checkout", { orderId })'],replacements:1},{name:"jobs.ts",source:`import * as metrics from "@example/telemetry"

export function startJob(id: string) {
  metrics.track("job_started", { id })
}

export function preview(metrics: { track: (event: string) => void }) {
  metrics.track("preview")
}
`,expected:['  metrics.record("job_started", { id })','  metrics.track("preview")'],replacements:1},{name:"notes.ts",source:`const legacy = { track: (event: string) => event }

export const example = 'legacy.track("checkout")'
export const log = legacy.track("documentation")
`,expected:['export const log = legacy.track("documentation")',`export const example = 'legacy.track("checkout")'`],replacements:0}],W=`declare variable $source as xs:string external;
declare variable $bindings as map(*) external;

(: Keep positions and named nodes in the visible tree, with text at the leaves. :)
declare function local:display-tree($node as element()) as element() {
  element { node-name($node) } {
    $node/@*,
    if ($node/*) then $node/* ! local:display-tree(.)
    else text { string($node) }
  }
};

let $tree := tree-sitter:parse($source, "typescript", {
  "positions": true(), "highlights": false(), "injections": false()
})
let $plan :=
  <change-plan>{
    for $callee in $tree//call_expression/member_expression[@field = "function"]
    let $property := $callee/*[@field = "property"][string(.) = "track"]
    where exists($property)
    let $key := string($property/@line) || ":" || string($property/@column)
    let $binding := $bindings($key)
    return <candidate line="{$property/@line}" column="{$property/@column}"
                      action="{if ($binding?safe) then 'rename' else 'skip'}">{
      if (exists($binding)) then (
        attribute start { $binding?start },
        attribute end { $binding?end }
      ) else (),
      <callee>{string($callee)}</callee>,
      <evidence>{
        if ($binding?safe) then
          "TypeScript resolves the receiver to namespace import " ||
          $binding?receiver || " from @example/telemetry at line " || $binding?bindingLine || "."
        else if (exists($binding)) then $binding?reason
        else "No supported binding proof for this call."
      }</evidence>,
      if ($binding?safe) then <replace old="track" new="record"/> else ()
    }</candidate>
  }</change-plan>
return map {
  "tree": serialize(local:display-tree($tree/*), map { "method": "xml", "indent": true() }),
  "invalid": exists($tree//(ERROR | *[@missing = "true"])),
  "plan": serialize($plan, map { "method": "xml", "indent": true() }),
  "candidates": array {
    for $entry in $plan/candidate
    return map {
      "line": xs:integer($entry/@line),
      "column": xs:integer($entry/@column),
      "start": $entry/@start ! xs:integer(.),
      "end": $entry/@end ! xs:integer(.),
      "action": string($entry/@action),
      "callee": string($entry/callee),
      "evidence": string($entry/evidence),
      "replacement": string($entry/replace/@new)
    }
  }
}
`,ve={class:"migration","aria-label":"TypeScript migration playground"},fe={class:"workspace-bar"},ge={class:"files",role:"group","aria-label":"Project files"},he=["aria-pressed","onClick"],ye={class:"actions"},_e={class:"status",role:"status"},ke={key:0,class:"error",role:"alert"},be={class:"migration-grid"},xe={class:"edit-panel"},we=["onKeydown"],$e={class:"inspection"},Te={class:"steps",role:"group","aria-label":"Migration views"},Se=["aria-pressed","disabled","onClick"],Re={key:0,class:"evidence"},Ce={class:"call-sites",role:"group","aria-label":"Call sites"},Pe=["aria-pressed","onClick"],Ve={key:0,class:"explanation","aria-live":"polite"},je={key:2,class:"file-message error",role:"alert"},Ee={key:3,class:"file-message"},Me={key:1,class:"checks"},Ne=ie({__name:"MigrationPlayground",setup(Z){const P=[{id:"diff",label:"Patch"},{id:"plan",label:"XML plan"},{id:"tree",label:"Syntax tree"},{id:"rule",label:"Selection rule"}],o=$(S.map(e=>({name:e.name,source:e.source}))),d=$(0),m=$("diff"),k=Q(),b=Q(),I=$(),h=$(!1),f=$(""),Y=u(()=>{var e;return(e=k.value)==null?void 0:e.some((t,n)=>o.value[n].source!==t.source)}),ee=u(()=>o.value.every((e,t)=>e.source===S[t].source)),V=u(()=>{var e;return(e=k.value)==null?void 0:e.map((t,n)=>o.value[n].source===t.source?t:void 0)}),x=u(()=>{var e;return(e=V.value)==null?void 0:e[d.value]}),w=u(()=>x.value&&!("error"in x.value)?x.value:void 0),L=u(()=>x.value&&"error"in x.value?x.value.error:void 0),q=u(()=>{var e;return((e=V.value)==null?void 0:e.filter(t=>!!t&&"edits"in t))??[]}),F=u(()=>q.value.filter(e=>e.edits>0).length),X=u(()=>q.value.reduce((e,t)=>e+t.edits,0)),j=u(()=>{var e;return((e=V.value)==null?void 0:e.filter(t=>t&&"error"in t).length)??0}),v=u(()=>{var e;return b.value??((e=w.value)==null?void 0:e.candidates[0])}),K=u(()=>{const e=v.value;return e&&e.start!=null&&e.end!=null?{start:e.start,end:e.end}:void 0}),z=u(()=>{var e;return ee.value&&((e=k.value)==null?void 0:e.map((t,n)=>({name:t.name,passed:"edits"in t&&t.edits===S[n].replacements&&S[n].expected.every(c=>t.updated.includes(c))})))}),B=u({get:()=>o.value[d.value].source,set:e=>{o.value[d.value].source=e,b.value=void 0}});let p,E,M=!1;function y(){clearTimeout(E),p==null||p.terminate(),p=void 0,M=!1,h.value=!1}async function N(){if(h.value)return;if(o.value.some(n=>n.source.length>12e3)){f.value="Use at most 12,000 characters per file in this example.";return}b.value=void 0,f.value="",h.value=!0;const e=p??new Worker(new URL("/assets/migration.worker-QK7z6PjH.js",import.meta.url),{type:"module"});p=e;const t=o.value.map(n=>({...n}));e.onmessage=({data:n})=>{p===e&&(clearTimeout(E),h.value=!1,n.result&&(k.value=n.result),f.value=n.error??"",n.result?(M=!0,m.value="diff"):y())},e.onerror=()=>{p===e&&(y(),f.value="The migration worker stopped. Run it again to restart it.")},E=setTimeout(()=>{p===e&&(y(),f.value="The analysis timed out. Try running it again.")},3e4);try{const n=M?void 0:(await pe()).wasm;p===e&&e.postMessage({wasm:n,files:t})}catch(n){if(p!==e)return;y(),f.value=n instanceof Error?n.message:String(n)}}function te(e){d.value=e,b.value=void 0}function O(e){b.value=e}async function ae(){var e;await ce(),(e=I.value)==null||e.revealMarker()}function ne(){y(),o.value=S.map(e=>({name:e.name,source:e.source})),k.value=void 0,b.value=void 0,f.value="",d.value=0,m.value="diff"}function re(e){var n;const t=(n=w.value)==null?void 0:n.candidates.find(c=>c.line+":"+c.column===e);t&&O(t)}function A(e,t,n){if(!t)return;const c='line="'+t.line+'" column="'+t.column+'"',a=e.indexOf("<"+n+" "+c);return a<0?void 0:{start:a,end:e.indexOf(">",a)+1}}const D=u(()=>{var n;const e=w.value;if(m.value==="rule")return{raw:W,documents:[{name:"migration-plan.xq",text:W,language:"xquery"}]};if(!e)return;if(m.value==="tree")return{raw:e.tree,documents:[{name:e.name+" · syntax tree",text:e.tree,language:"xml",highlight:A(e.tree,v.value,'property_identifier field="property"'),annotations:e.candidates.flatMap(c=>{const a=A(e.tree,c,'property_identifier field="property"');return a?[{id:c.line+":"+c.column,offset:a.start,label:"Show "+c.callee+" at source line "+c.line}]:[]})}]};if(m.value==="plan")return{raw:e.plan,documents:[{name:"Change plan (XML)",text:e.plan,language:"xml",highlight:A(e.plan,v.value,"candidate")}]};const t=e.diff||"No changes in "+e.name+".";return{raw:t,documents:[{name:e.name+" · patch",text:t,language:"diff",highlight:((n=v.value)==null?void 0:n.action)==="rename"?e.diffHighlights[v.value.line]:void 0},{name:e.name+" · proposed",text:e.updated,language:"typescript"}]}});return se(y),(e,t)=>{var n,c;return r(),s("section",ve,[i("div",fe,[i("div",ge,[(r(!0),s(g,null,C(o.value,(a,R)=>(r(),s("button",{key:a.name,type:"button","aria-pressed":d.value===R,onClick:Le=>te(R)},l(a.name),9,he))),128))]),i("div",ye,[h.value?(r(),s("button",{key:0,type:"button",class:"run",onClick:y},"Stop")):(r(),s("button",{key:1,type:"button",class:"run",onClick:N},"Run migration")),i("button",{type:"button",onClick:ne},"Reset")])]),i("p",_e,[h.value?(r(),s(g,{key:0},[T("Analyzing project…")],64)):k.value?(r(),s(g,{key:1},[T(l(X.value)+" proposed "+l(X.value===1?"edit":"edits")+" in "+l(F.value)+" "+l(F.value===1?"file":"files")+" ",1),j.value?(r(),s(g,{key:0},[T(" · "+l(j.value)+" "+l(j.value===1?"file needs":"files need")+" attention",1)],64)):_("",!0),Y.value?(r(),s(g,{key:1},[T(" · Run again to check changed files.")],64)):_("",!0)],64)):(r(),s(g,{key:2},[T("Run the migration to see which calls would change.")],64))]),f.value?(r(),s("p",ke,l(f.value),1)):_("",!0),i("div",be,[i("div",xe,[i("h2",null,l(o.value[d.value].name),1),i("div",{onKeydown:[U(H(N,["ctrl","prevent"]),["enter"]),U(H(N,["meta","prevent"]),["enter"])]},[G(de,{ref_key:"editor",ref:I,modelValue:B.value,"onUpdate:modelValue":t[0]||(t[0]=a=>B.value=a),rows:13,disabled:h.value,label:"Edit "+o.value[d.value].name,marker:K.value,language:"typescript"},null,8,["modelValue","disabled","label","marker"])],40,we)]),i("div",$e,[i("div",Te,[(r(),s(g,null,C(P,a=>i("button",{key:a.id,type:"button","aria-pressed":m.value===a.id,disabled:a.id!=="rule"&&a.id!=="diff"&&!w.value,onClick:R=>m.value=a.id},l(a.label),9,Se)),64))]),(n=w.value)!=null&&n.candidates.length&&m.value!=="rule"?(r(),s("div",Re,[t[1]||(t[1]=i("h3",null,"Call decisions",-1)),i("div",Ce,[(r(!0),s(g,null,C(w.value.candidates,a=>(r(),s("button",{key:a.line+":"+a.column,type:"button","aria-pressed":v.value===a,onClick:R=>O(a)},[i("strong",null,l(a.action==="rename"?"Rename":"Keep"),1),i("code",null,l(a.callee),1),i("span",null,"line "+l(a.line),1)],8,Pe))),128))]),v.value?(r(),s("div",Ve,[i("strong",null,"Why this "+l(v.value.action==="rename"?"matched":"stays"),1),i("p",null,l(v.value.evidence),1),K.value?(r(),s("button",{key:0,type:"button",onClick:ae},"Show source line "+l(v.value.line),1)):_("",!0)])):_("",!0)])):_("",!0),D.value?(r(),le(me,{key:m.value+d.value,result:D.value,preferred:"source",title:(c=P.find(a=>a.id===m.value))==null?void 0:c.label,onAnnotation:re},null,8,["result","title"])):L.value?(r(),s("p",je,l(o.value[d.value].name)+" · "+l(L.value),1)):(r(),s("p",Ee,"Run the migration to review changes for "+l(o.value[d.value].name)+".",1))])]),z.value?(r(),s("div",Me,[t[2]||(t[2]=i("h2",null,"Example checks",-1)),i("ul",null,[(r(!0),s(g,null,C(z.value,a=>(r(),s("li",{key:a.name},[i("code",null,l(a.name),1),i("span",{class:oe({failed:!a.passed})},l(a.passed?"Passed":"Failed"),3)]))),128))])])):_("",!0)])}}}),Ae=ue(Ne,[["__scopeId","data-v-be1ec64e"]]),ze=JSON.parse('{"title":"Review a TypeScript migration","description":"See which TypeScript calls a migration would change, inspect the evidence, and review the diff.","frontmatter":{"title":"Review a TypeScript migration","aside":false,"sidebar":false,"description":"See which TypeScript calls a migration would change, inspect the evidence, and review the diff."},"headers":[],"relativePath":"playground/migration.md","filePath":"playground/migration.md"}'),Ie={name:"playground/migration.md"},Be=Object.assign(Ie,{setup(Z){return(P,o)=>(r(),s("div",null,[o[0]||(o[0]=J('<div class="migration-page"><p><a href="/playground/">← Playground</a></p><h1 id="review-a-typescript-migration" tabindex="-1">Review a TypeScript migration <a class="header-anchor" href="#review-a-typescript-migration" aria-label="Permalink to &quot;Review a TypeScript migration&quot;">​</a></h1><p>The telemetry library renamed <code>track()</code> to <code>record()</code>. Run the migration, then select a call beside the patch to see why it changes or stays. Try <code>jobs.ts</code>, where two calls spelled <code>metrics.track()</code> refer to different declarations.</p></div>',1)),G(Ae),o[1]||(o[1]=J('<h2 id="from-source-to-diff" tabindex="-1">From source to diff <a class="header-anchor" href="#from-source-to-diff" aria-label="Permalink to &quot;From source to diff&quot;">​</a></h2><p>Tree-sitter gives SXML an XML syntax tree. The TypeScript checker supplies evidence about which declaration each receiver refers to. XQuery combines those two inputs to make an XML change plan. Each proposed edit records the source position, the reason it matched, and the replacement. The diff applies those edits to a copy of the input.</p><p>This example handles direct calls of the form <code>name.track()</code> where <code>name</code> is a namespace import from the sample telemetry package. Edit the sample files to try a different import alias or introduce a shadowing declaration. The three example checks use the original project.</p><p><a href="/reference/tree-sitter/parse">Tree-sitter reference</a> · <a href="/reference/xquery">XQuery guide</a></p>',4))]))}});export{ze as __pageData,Be as default};
