import{d as L,v as V,x as D,o as i,c as o,j as s,F as R,B as X,t as g,k as O,Z as F,a0 as C,E as b,e as $,w as I,p as c,G as N,g as Q,_ as G,a2 as S}from"./chunks/framework.BQHtOixh.js";import{C as K,e as U}from"./chunks/theme.CMTUIpGf.js";import{R as z}from"./chunks/ResultViewer.D0u_-j79.js";import"./chunks/ResultSource.0jKPrP0d.js";const m=[{id:"settlements",label:"Cities & towns",description:"Filter settlement nodes and turn their coordinates into map points.",view:"map",query:`(: Longitude comes first in GeoJSON. :)
map {
  "type": "FeatureCollection",
  "features": array {
    for $place in /estonia/place[@kind = ("city", "town")]
    order by string($place/@name)
    return map {
      "type": "Feature",
      "geometry": map {
        "type": "Point",
        "coordinates": [xs:decimal($place/@lon), xs:decimal($place/@lat)]
      },
      "properties": map {
        "name": string($place/@name),
        "kind": string($place/@kind),
        "osm_id": string($place/@id)
      }
    }
  }
}`},{id:"coast",label:"Lighthouses",description:"Follow Estonia’s coastline and islands through mapped lighthouses.",view:"map",query:`map {
  "type": "FeatureCollection",
  "features": array {
    for $light in /estonia/place[@kind = "lighthouse"]
    order by xs:decimal($light/@lon)
    return map {
      "type": "Feature",
      "geometry": map {
        "type": "Point",
        "coordinates": [xs:decimal($light/@lon), xs:decimal($light/@lat)]
      },
      "properties": map {
        "name": string($light/@name), "kind": "lighthouse",
        "osm_id": string($light/@id)
      }
    }
  }
}`},{id:"rail",label:"Main railways",description:"Turn ordered OSM way coordinates into lines and follow the rail network.",view:"map",query:`map {
  "type": "FeatureCollection",
  "features": array {
    for $way in /estonia/rail
    return map {
      "type": "Feature",
      "geometry": map {
        "type": "LineString",
        "coordinates": array {
          for $point in $way/pt
          return [xs:decimal($point/@lon), xs:decimal($point/@lat)]
        }
      },
      "properties": map {
        "name": string($way/@name), "kind": "rail",
        "osm_id": string($way/@id)
      }
    }
  }
}`},{id:"lookouts",label:"Viewpoints",description:"Return ordinary records. The viewer can plot rows with longitude and latitude.",view:"table",query:`array {
  for $point in /estonia/place[@kind = "viewpoint"]
  order by string($point/@name)
  return map {
    "name": string($point/@name),
    "latitude": xs:decimal($point/@lat),
    "longitude": xs:decimal($point/@lon),
    "osm_id": string($point/@id)
  }
}`},{id:"counts",label:"Count by kind",description:"Group points by their OSM category. Return a label and a count for each bar.",view:"chart",query:`array {
  for $place in /estonia/place
  group by $kind := string($place/@kind)
  order by count($place) descending, $kind
  return map { "label": $kind, "value": count($place) }
}`}],J={class:"osm-workspace","aria-label":"Estonia XQuery playground"},W={class:"presets",role:"group","aria-label":"Ready-to-run queries"},j=["aria-pressed","onClick"],Z={class:"osm-grid"},H={class:"query-panel"},Y=["onKeydown"],ee={class:"query-controls"},ae=["disabled"],te={role:"status"},re={key:0,class:"query-error",role:"alert"},se=["href"],ne=L({__name:"OsmPlayground",setup(T){const l=c(m[0].query),d=c(m[0].id),E=c(m[0].description),v=c("map"),w=N(),p=c(!1),n=c("");let r,y=!1,_=!1,k,f;function P(){return f??(f=fetch(Q("/playground/estonia.xml")).then(e=>{if(!e.ok)throw new Error("Could not load the Estonia extract.");return e.text()}).catch(e=>{throw f=void 0,e})),f}function u(){clearTimeout(k),r==null||r.terminate(),r=void 0,y=!1,p.value=!1}function M(){if(r)return r;const e=new Worker(new URL("/assets/query-playground.worker-CbSbXFpu.js",import.meta.url),{type:"module"});return r=e,e.onmessage=({data:a})=>{r===e&&(clearTimeout(k),p.value=!1,y=a.ready,n.value=a.error??"",a.result&&(w.value=a.result))},e.onerror=()=>{r===e&&(u(),n.value="The query worker stopped. Run the query again to restart it.")},e}async function h(){if(p.value||!l.value.trim()||_)return;const e=M(),a=l.value;n.value="",p.value=!0,k=setTimeout(()=>{r===e&&(u(),n.value="The run timed out. Try selecting fewer results and run again.")},2e4);try{if(y)e.postMessage({program:a});else{const[t,q]=await Promise.all([U(),P()]);if(r!==e)return;e.postMessage({runtime:t,xml:q,program:a}),y=!0}}catch(t){if(r!==e)return;u(),n.value=t instanceof Error?t.message:String(t)}}function B(e){p.value&&u(),d.value=e.id,E.value=e.description,l.value=e.query,v.value=e.view,h()}function A(){u(),n.value="Query stopped."}function x(e){const a=e.osm_id;if(!(typeof a!="string"||!/^\d+$/.test(a)))return"https://www.openstreetmap.org/"+(e.kind==="rail"?"way":"node")+"/"+a}return V(()=>{h()}),D(()=>{_=!0,u()}),(e,a)=>(i(),o("section",J,[s("div",W,[(i(!0),o(R,null,X(O(m),t=>(i(),o("button",{key:t.id,type:"button","aria-pressed":d.value===t.id,onClick:q=>B(t)},g(t.label),9,j))),128))]),s("div",Z,[s("div",H,[a[1]||(a[1]=s("div",{class:"query-header"},[s("h2",null,"XQuery"),s("a",{href:"#xquery-primer"},"Syntax primer ↓")],-1)),s("p",null,g(E.value),1),s("div",{onKeydown:[F(C(h,["ctrl","prevent"]),["enter"]),F(C(h,["meta","prevent"]),["enter"])]},[b(K,{modelValue:l.value,"onUpdate:modelValue":a[0]||(a[0]=t=>l.value=t),rows:16,disabled:!1,label:"Editable XQuery",language:"xpath"},null,8,["modelValue"])],40,Y),s("div",ee,[p.value?(i(),o("button",{key:0,type:"button",class:"run",onClick:A},"Stop")):(i(),o("button",{key:1,type:"button",class:"run",disabled:!l.value.trim(),onClick:h},"Run query",8,ae)),s("span",te,g(p.value?"Running…":"Ctrl / ⌘ + Enter"),1)]),n.value?(i(),o("p",re,g(n.value),1)):$("",!0)]),b(z,{result:w.value,preferred:v.value,"map-context":"estonia"},{details:I(({row:t})=>[x(t)?(i(),o("a",{key:0,href:x(t),target:"_blank",rel:"noopener noreferrer"},"Open in OpenStreetMap ↗",8,se)):$("",!0)]),_:1},8,["result","preferred"])])]))}}),ie=G(ne,[["__scopeId","data-v-310aa597"]]),ce=JSON.parse('{"title":"SXML playground","description":"Explore Estonia, investigate real Kubernetes CI reports, and turn data into SVG in your browser.","frontmatter":{"title":"SXML playground","aside":false,"sidebar":false,"description":"Explore Estonia, investigate real Kubernetes CI reports, and turn data into SVG in your browser."},"headers":[],"relativePath":"playground/index.md","filePath":"playground/index.md"}'),oe={name:"playground/index.md"},he=Object.assign(oe,{setup(T){return(l,d)=>(i(),o("div",null,[d[0]||(d[0]=S('<div class="estonia-page"><h1 id="sxml-playground" tabindex="-1">SXML playground <a class="header-anchor" href="#sxml-playground" aria-label="Permalink to &quot;SXML playground&quot;">​</a></h1><nav class="playground-sections" aria-label="Playground sections"><a href="#query-your-way-across-estonia"><strong>Explore Estonia</strong><span>Query towns, railways, and lighthouses on a map.</span></a><a href="/playground/kubernetes"><strong>Investigate Kubernetes CI</strong><span>Compare real test runs and trace a failure back to its report.</span></a><a href="/playground/visualize"><strong>Make art with SVG</strong><span>Print patterns, remix palettes, and light up a firefly garden.</span></a></nav><h2 id="query-your-way-across-estonia" tabindex="-1">Query your way across Estonia <a class="header-anchor" href="#query-your-way-across-estonia" aria-label="Permalink to &quot;Query your way across Estonia&quot;">​</a></h2><p>Run a query to trace the rail network, find lighthouses, or count settlements. Then edit it and see what changes. SXML runs the query in your browser.</p></div>',1)),b(ie),d[1]||(d[1]=S(`<p>Data © <a href="https://www.openstreetmap.org/copyright" target="_blank" rel="noreferrer">OpenStreetMap contributors</a>, available under the <a href="https://opendatacommons.org/licenses/odbl/1-0/" target="_blank" rel="noreferrer">ODbL</a>. The playground uses a compact selection from <a href="https://download.geofabrik.de/europe/estonia.html" target="_blank" rel="noreferrer">Geofabrik’s Estonia extract</a> on 1 December 2026. Boundaries are from <a href="https://www.naturalearthdata.com/" target="_blank" rel="noreferrer">Natural Earth</a>. <a href="/playground/data">Dataset and reproduction steps</a></p><div class="estonia-primer"><h2 id="xquery-primer" tabindex="-1">XQuery primer <a class="header-anchor" href="#xquery-primer" aria-label="Permalink to &quot;XQuery primer&quot;">​</a></h2><p>XQuery reads values and constructs a result. In this playground, the input is an XML document with one <code>estonia</code> element. It has <code>place</code> children for selected named OSM nodes and <code>rail</code> children for main railway ways.</p><h3 id="select-and-filter" tabindex="-1">Select and filter <a class="header-anchor" href="#select-and-filter" aria-label="Permalink to &quot;Select and filter&quot;">​</a></h3><p>A slash follows a level of the tree. A predicate in square brackets keeps the matching items. An at-sign selects an attribute. This expression returns the names of the cities.</p><div class="language-xquery vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">xquery</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">/estonia/place[@kind = </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;city&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">]/@name ! </span><span style="--shiki-light:#6F42C1;--shiki-dark:#B392F0;">string</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">(.)</span></span></code></pre></div><p>Try changing <code>city</code> to <code>lighthouse</code>. The bang evaluates the expression to its right once per item, with <code>.</code> standing for that item.</p><h3 id="build-a-table" tabindex="-1">Build a table <a class="header-anchor" href="#build-a-table" aria-label="Permalink to &quot;Build a table&quot;">​</a></h3><p>Use <code>for</code> to name each item, <code>where</code> to filter, <code>order by</code> to sort, and <code>return</code> to say what each item contributes. An array of maps turns into rows and columns in the viewer.</p><div class="language-xquery vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">xquery</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">array {</span></span>
<span class="line"><span style="--shiki-light:#D73A49;--shiki-dark:#F97583;">  for</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;"> $place </span><span style="--shiki-light:#D73A49;--shiki-dark:#F97583;">in</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;"> /estonia/place</span></span>
<span class="line"><span style="--shiki-light:#D73A49;--shiki-dark:#F97583;">  where</span><span style="--shiki-light:#6F42C1;--shiki-dark:#B392F0;"> starts-with</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">($place/@name, </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;T&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">)</span></span>
<span class="line"><span style="--shiki-light:#D73A49;--shiki-dark:#F97583;">  order</span><span style="--shiki-light:#D73A49;--shiki-dark:#F97583;"> by</span><span style="--shiki-light:#6F42C1;--shiki-dark:#B392F0;"> string</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">($place/@name)</span></span>
<span class="line"><span style="--shiki-light:#D73A49;--shiki-dark:#F97583;">  return</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;"> map {</span></span>
<span class="line"><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">    &quot;name&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#6F42C1;--shiki-dark:#B392F0;">string</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">($place/@name),</span></span>
<span class="line"><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">    &quot;kind&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#6F42C1;--shiki-dark:#B392F0;">string</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">($place/@kind)</span></span>
<span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">  }</span></span>
<span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">}</span></span></code></pre></div><h3 id="put-the-result-on-a-map" tabindex="-1">Put the result on a map <a class="header-anchor" href="#put-the-result-on-a-map" aria-label="Permalink to &quot;Put the result on a map&quot;">​</a></h3><p>Add numeric <code>longitude</code> and <code>latitude</code> fields to each row and choose <strong>Map</strong>. Convert the untyped coordinate attributes with <code>xs:decimal()</code>. For lines or polygons, return a GeoJSON feature or collection. GeoJSON coordinate arrays put longitude first, as the <strong>Main railways</strong> query shows. <strong>Raw</strong> shows the serialized answer for any query.</p><p>For a chart, try <strong>Count by kind</strong>, which returns a <code>label</code> and numeric <code>value</code> for each bar. To see the other shapes the viewer understands, open the <a href="/playground/visualize">SVG art studio</a>.</p><h3 id="look-up-a-construct" tabindex="-1">Look up a construct <a class="header-anchor" href="#look-up-a-construct" aria-label="Permalink to &quot;Look up a construct&quot;">​</a></h3><table tabindex="0"><thead><tr><th>To do this</th><th>Use</th></tr></thead><tbody><tr><td>Select child elements and attributes</td><td><a href="/reference/xpath-reference/">XPath paths and predicates</a></td></tr><tr><td>Bind names, filter, sort, or group rows</td><td><a href="/reference/xquery">XQuery expressions and FLWOR</a></td></tr><tr><td>Count, compare, or convert values</td><td><a href="/reference/">Functions and operators</a></td></tr><tr><td>Construct a new XML document from a query</td><td><a href="/book/query-the-calculation">Dependency report exercise</a></td></tr></tbody></table></div>`,2))]))}});export{ce as __pageData,he as default};
