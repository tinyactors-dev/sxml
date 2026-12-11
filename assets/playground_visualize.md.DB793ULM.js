import{d as se,p as d,v as re,x as ie,o as s,c as i,j as t,F as M,B as N,t as c,k as O,e as _,Z as Q,a0 as z,b as j,E as W,N as ne,a as B,h as T,_ as oe,a2 as le}from"./chunks/framework.BQHtOixh.js";import{C as K,e as pe}from"./chunks/theme.tRuVyy8l.js";import{R as de}from"./chunks/ResultSource.BG3LlMLi.js";const V=[{name:"Sundown",ink:"#160f2d",first:"#ffb343",second:"#f44192",third:"#a171ff"},{name:"Lagoon",ink:"#082a31",first:"#ceff8d",second:"#3bd6cc",third:"#558dff"},{name:"Riso",ink:"#f8ead1",first:"#eb452c",second:"#28349c",third:"#f4a621"}];function J(G,v,r){const{ink:f,first:E,second:w,third:b}=r;return`<art count="${G}" phase="${v}">
  <palette ink="${f}" first="${E}" second="${w}" third="${b}"/>
</art>`}const R=`declare default element namespace "http://www.w3.org/2000/svg";
`,A=`let $art := /*:art
let $p := $art/*:palette
let $count := max((1, min((96, xs:integer($art/@count)))))
let $phase := xs:integer($art/@phase)
`,ue=R+`
(: Define a petal once, then stamp it using rotations and a palette. :)
declare function local:petal($angle, $color) {
  <use href="#petal" transform="rotate({$angle})"
       stroke="{$color}" fill="{$color}" fill-opacity=".09"/>
};

`+A+`return
<svg viewBox="0 0 720 460">
  <title>Petal press</title>
  <defs>
    <path id="petal" d="M0 0 C-138 -54 -76 -198 0 -196 C76 -198 138 -54 0 0Z"/>
    <radialGradient id="halo">
      <stop stop-color="{$p/@third}" stop-opacity=".26"/>
      <stop offset="1" stop-color="{$p/@ink}" stop-opacity="0"/>
    </radialGradient>
  </defs>
  <rect width="720" height="460" fill="{$p/@ink}"/>
  <ellipse cx="360" cy="230" rx="306" ry="225" fill="url(#halo)"/>
  <g transform="translate(360 230)" stroke-width="1.25">
    <g fill="none" stroke="{$p/@first}" stroke-opacity=".35">
      <circle r="213"/><circle r="205" stroke-dasharray="1 9"/>
    </g>
    {
      let $colors := ($p/@first, $p/@second, $p/@third)
      return for $i in 0 to ($count - 1)
      return local:petal($phase + 360 * $i div $count, $colors[$i mod 3 + 1])
    }
    <circle r="6" fill="{$p/@first}"/>
  </g>
</svg>`,ce=R+`
(: Sample a wave across the canvas, then turn the samples into a path. :)
declare function local:wave($row, $phase) {
  string-join(
    for $i in 0 to 90
    let $x := $i * 8
    let $t := $i div 15 + $row div 11 + $phase div 20
    let $y := 65 + $row * 8 + 37 * math:sin($t) + 22 * math:cos($t * 1.7)
    return (if ($i = 0) then "M" else "L") || $x || "," || round($y, 2),
    " "
  )
};

`+A+`return
<svg viewBox="0 0 720 460">
  <title>Signal tide</title>
  <defs>
    <linearGradient id="current" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop stop-color="{$p/@first}"/>
      <stop offset=".5" stop-color="{$p/@second}"/>
      <stop offset="1" stop-color="{$p/@third}"/>
    </linearGradient>
  </defs>
  <rect width="720" height="460" fill="{$p/@ink}"/>
  <circle cx="{500 + $phase mod 140}" cy="122" r="52" fill="{$p/@first}" opacity=".72"/>
  <g stroke="url(#current)" fill="none">
    {
      for $i in 0 to ($count - 1)
      return <path d="{local:wave($i, $phase)}" stroke-width="{if ($i mod 5 = 0) then 2 else .8}"
                   opacity="{if ($i mod 5 = 0) then .95 else .5}"/>
    }
  </g>
</svg>`,he=`<xsl:stylesheet version="3.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns="http://www.w3.org/2000/svg" exclude-result-prefixes="xs">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:template match="/art">
    <xsl:variable name="count" select="max((1, min((48, xs:integer(@count)))))"/>
    <xsl:variable name="phase" select="xs:integer(@phase)"/>
    <xsl:variable name="in" select="."/>
    <svg viewBox="0 0 720 460">
      <title>Patchwork</title>
      <rect width="720" height="460" fill="{palette/@ink}"/>
      <xsl:for-each select="1 to $count">
        <xsl:variable name="i" select=". - 1"/>
        <xsl:call-template name="tile">
          <xsl:with-param name="x" select="120 + ($i mod 8) * 60"/>
          <xsl:with-param name="y" select="50 + ($i idiv 8) * 60"/>
          <xsl:with-param name="turn" select="($i * 13 + $i idiv 8 + $phase idiv 12) mod 4"/>
          <xsl:with-param name="colors" select="$in/palette/(@first, @second, @third)"/>
        </xsl:call-template>
      </xsl:for-each>
    </svg>
  </xsl:template>
  <xsl:template name="tile">
    <xsl:param name="x"/><xsl:param name="y"/>
    <xsl:param name="turn"/><xsl:param name="colors"/>
    <g transform="translate({$x} {$y})">
      <rect width="59" height="59" fill="{$colors[$turn mod 3 + 1]}"/>
      <g transform="rotate({90 * $turn} 29.5 29.5)">
        <path d="M0 59 A59 59 0 0 1 59 0 V59Z" fill="{$colors[($turn + 1) mod 3 + 1]}"/>
        <circle cx="45" cy="45" r="7" fill="{$colors[($turn + 2) mod 3 + 1]}"/>
      </g>
    </g>
  </xsl:template>
</xsl:stylesheet>`,ge=R+`
declare function local:fly($i, $phase, $p) {
  let $angle := $i * 2.39996323 + $phase div 22
  let $radius := 12 * math:sqrt($i)
  let $x := 360 + 2.3 * $radius * math:cos($angle)
  let $y := 230 + 1.55 * $radius * math:sin($angle)
  let $colors := ($p/@first, $p/@second, $p/@third)
  return <g class="fly" role="button" tabindex="0" aria-label="Firefly {$i}" aria-pressed="false"
            transform="translate({$x} {$y})" fill="{$colors[$i mod 3 + 1]}">
    <circle r="15" fill="transparent"/>
    <circle class="glow" r="34" fill="transparent" pointer-events="none"/>
    <circle class="spark" r="{3 + $i mod 4}" pointer-events="none"/>
  </g>
};

`+A+`return
<svg viewBox="0 0 720 460">
  <title>Firefly garden</title>
  <style>
    .fly {{ cursor: pointer; }}
    .fly:focus-visible {{ outline: none; }}
    .fly:focus-visible .spark {{ stroke: white; stroke-width: 2; }}
    .fly .spark {{ transition: r .25s; }}
    .fly.lit .spark {{ r: 12; }}
    .fly.lit .glow {{ fill: inherit; opacity: .23; }}
  </style>
  <rect width="720" height="460" fill="{$p/@ink}"/>
  <g stroke="{$p/@third}" fill="none" opacity=".21">
    <ellipse cx="360" cy="230" rx="306" ry="198"/>
    <ellipse cx="360" cy="230" rx="246" ry="164" stroke-dasharray="1 8"/>
  </g>
  {for $i in 1 to $count return local:fly($i, $phase, $p)}
  <script><![CDATA[
    document.querySelectorAll('.fly').forEach(fly => {
      function toggle() {
        const lit = fly.classList.toggle('lit');
        fly.setAttribute('aria-pressed', String(lit));
      }
      fly.addEventListener('click', toggle);
      fly.addEventListener('keydown', event => {
        if (['Enter', ' '].includes(event.key)) {
          event.preventDefault();
          toggle();
        }
      });
    });
  ]]><\/script>
</svg>`,S=[{name:"Petal press",engine:"xquery",program:ue,count:32,amounts:[12,32,60],control:"Petals",palette:0,hint:"Stamp one path around a circle. Change the petal count, then find local:petal() in the query."},{name:"Signal tide",engine:"xquery",program:ce,count:40,amounts:[16,28,40],control:"Lines",palette:1,hint:"Sample sine and cosine to draw each contour. Shift the phase to move the waves."},{name:"Patchwork",engine:"xslt",program:he,count:48,amounts:[16,32,48],control:"Tiles",palette:2,hint:"Make a quilt from a named XSLT template. Shift the phase to rotate the tiles."},{name:"Firefly garden",engine:"xquery",program:ge,count:40,amounts:[14,26,40],control:"Fireflies",palette:0,hint:"Grow a spiral with XQuery. Enable SVG scripts, then tap a firefly or use Tab and Enter to make it glow."}],ke={class:"studio","aria-label":"SVG art studio"},me={class:"exhibits",role:"group","aria-label":"Choose an artwork"},ye=["aria-pressed","onClick"],ve={class:"workspace"},fe={class:"stage"},Ee={class:"tabs",role:"group","aria-label":"Studio views"},we=["aria-pressed"],be=["aria-pressed"],$e=["aria-pressed"],xe=["disabled","aria-pressed"],Fe={key:0,class:"canvas"},qe=["srcdoc","title"],Se=["src","alt"],Ce={key:2,role:"status"},_e={key:3},Te=["onKeydown"],Ve={key:2,class:"editor"},Be={class:"controls"},Ge=["aria-label"],Xe={class:"buttons"},Le=["disabled","aria-pressed","onClick"],Pe={class:"control-group",role:"group","aria-label":"Color palette"},Me={class:"buttons"},Ne=["disabled","aria-pressed","onClick"],Re={class:"buttons"},Ae=["disabled"],De={class:"buttons actions"},Ie=["aria-pressed"],Ue={key:0,role:"status"},Oe={key:1,role:"alert",class:"error"},Qe=se({__name:"SvgPlayground",setup(G){const v=d(0),r=T(()=>S[v.value]),f=d(S[0].palette),E=d(S[0].count),w=d(0),b=d(S[0].program),x=d(J(E.value,w.value,V[f.value])),g=d(""),k=d(""),l=d(!1),D=d(!1),n=d("art"),F=d(!1),C=d(!1);let h,X;function $(){clearTimeout(X),h==null||h.terminate(),h=void 0,l.value=!1}async function q(){if(l.value||!b.value.trim())return;const u={engine:r.value.engine,program:b.value,source:x.value,method:"xml",resources:{}};l.value=!0,k.value="",F.value=!1,X=setTimeout(()=>{$(),k.value="Drawing took too long. Try fewer marks or reset the example."},2e4);let e=h;try{if(!e){e=new Worker(new URL("/assets/book-exercise.worker-BVNhO-wH.js",import.meta.url),{type:"module"}),h=e,e.onmessage=({data:o})=>{h===e&&(clearTimeout(X),l.value=!1,k.value=o.error||o.startupError||"",o.startupError?$():o.output!==void 0&&(g.value=o.output,C.value=!1))},e.onerror=()=>{h===e&&($(),k.value="The drawing engine stopped. Try drawing again.")};const p=await pe();if(h!==e)return;e.postMessage({kind:"warm",runtime:p})}e.postMessage({kind:"run",job:u})}catch(p){if(h!==e)return;$(),k.value=p instanceof Error?p.message:String(p)}}function I(u){l.value&&$(),v.value=u,f.value=r.value.palette,E.value=r.value.count,w.value=0,b.value=r.value.program,x.value=J(E.value,w.value,V[f.value]),g.value="",n.value="art",q()}function L(u,e){const p=new DOMParser().parseFromString(x.value,"application/xml"),o=p.documentElement,a=o.querySelector("palette");if(o.tagName!=="art"||!a||p.querySelector("parsererror")){k.value="Fix the input XML or reset the example to use these controls.";return}if(u==="palette"){f.value=e;const{ink:y,first:P,second:Y,third:ee}=V[e];for(const[te,ae]of Object.entries({ink:y,first:P,second:Y,third:ee}))a.setAttribute(te,ae)}else u==="count"?E.value=e:w.value=e,o.setAttribute(u,String(e));x.value=new XMLSerializer().serializeToString(o).replace(/><palette/,`>
  <palette`).replace(/\/><\/art>/,`/>
</art>`),n.value="art",q()}const m=T(()=>{var p,o;if(!D.value||!g.value||g.value.endsWith(`
… (output truncated)`))return;const u=new DOMParser().parseFromString(g.value,"image/svg+xml"),e=u.documentElement;if(!(e.localName!=="svg"||e.namespaceURI!=="http://www.w3.org/2000/svg"||u.querySelector("parsererror")))return{markup:new XMLSerializer().serializeToString(e),label:((o=(p=e.querySelector("title"))==null?void 0:p.textContent)==null?void 0:o.trim())||"Generated artwork",scripted:e.getElementsByTagNameNS(e.namespaceURI,"script").length>0}}),Z=T(()=>m.value?"data:image/svg+xml;charset=utf-8,"+encodeURIComponent(m.value.markup):""),U=T(()=>{var e;return!F.value||!((e=m.value)!=null&&e.scripted)?"":`<!doctype html><meta charset="utf-8">
  <meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'">
  <style>html,body{margin:0;width:100%;height:100%;overflow:hidden}svg{display:block;width:100%;height:100%;}</style>
  <body>
  <script>
    const xml = new DOMParser().parseFromString(${JSON.stringify(m.value.markup).replace(/</g,"\\u003c")}, 'image/svg+xml');
    const artwork = document.importNode(xml.documentElement, true);
    const scripts = Array.from(artwork.getElementsByTagNameNS(artwork.namespaceURI, 'script'));
    scripts.forEach(script => script.remove());
    document.body.append(artwork);
    scripts.forEach(source => {
      const script = document.createElementNS(artwork.namespaceURI, 'script');
      script.textContent = source.textContent;
      artwork.append(script);
    });
  <\/script>`});async function H(){try{await navigator.clipboard.writeText(g.value),C.value=!0}catch{C.value=!1}}return re(()=>{D.value=!0,q()}),ie($),(u,e)=>{var p,o;return s(),i("section",ke,[t("div",me,[(s(!0),i(M,null,N(O(S),(a,y)=>(s(),i("button",{key:a.name,type:"button","aria-pressed":v.value===y,onClick:P=>I(y)},c(a.name),9,ye))),128))]),t("div",ve,[t("div",fe,[t("div",Ee,[t("button",{type:"button","aria-pressed":n.value==="art",onClick:e[0]||(e[0]=a=>n.value="art")},"Artwork",8,we),t("button",{type:"button","aria-pressed":n.value==="program",onClick:e[1]||(e[1]=a=>n.value="program")},"Edit "+c(r.value.engine==="xslt"?"XSLT":"XQuery"),9,be),t("button",{type:"button","aria-pressed":n.value==="xml",onClick:e[2]||(e[2]=a=>n.value="xml")},"Edit XML",8,$e),t("button",{type:"button",disabled:!g.value,"aria-pressed":n.value==="svg",onClick:e[3]||(e[3]=a=>n.value="svg")},"Generated SVG",8,xe)]),n.value==="art"?(s(),i("div",Fe,[U.value?(s(),i("iframe",{key:0,srcdoc:U.value,sandbox:"allow-scripts",title:((p=m.value)==null?void 0:p.label)+" interactive artwork",referrerpolicy:"no-referrer"},null,8,qe)):m.value?(s(),i("img",{key:1,src:Z.value,alt:m.value.label},null,8,Se)):l.value?(s(),i("p",Ce,"Drawing…")):g.value?(s(),i("p",_e,"The program must return an SVG element to display artwork.")):_("",!0)])):n.value==="program"||n.value==="xml"?(s(),i("div",{key:1,class:"editor",onKeydown:[Q(z(q,["ctrl","prevent"]),["enter"]),Q(z(q,["meta","prevent"]),["enter"])]},[n.value==="program"?(s(),j(K,{key:"program",modelValue:b.value,"onUpdate:modelValue":e[4]||(e[4]=a=>b.value=a),language:r.value.engine==="xquery"?"xpath":void 0,rows:19,disabled:l.value,label:r.value.engine==="xslt"?"Editable XSLT":"Editable XQuery"},null,8,["modelValue","language","disabled","label"])):(s(),j(K,{key:"xml",modelValue:x.value,"onUpdate:modelValue":e[5]||(e[5]=a=>x.value=a),rows:12,disabled:l.value,label:"Input XML"},null,8,["modelValue","disabled"]))],40,Te)):(s(),i("div",Ve,[t("button",{type:"button",class:"copy",onClick:H},c(C.value?"Copied":"Copy SVG"),1),W(de,{document:{name:"artwork.svg",text:g.value,language:"xml"}},null,8,["document"])]))]),t("div",Be,[t("h2",null,c(r.value.name),1),t("p",null,c(r.value.hint),1),t("div",{class:"control-group",role:"group","aria-label":r.value.control},[t("strong",null,c(r.value.control),1),t("div",Xe,[(s(!0),i(M,null,N(r.value.amounts,a=>(s(),i("button",{key:a,type:"button",disabled:l.value,"aria-pressed":E.value===a,onClick:y=>L("count",a)},c(a),9,Le))),128))])],8,Ge),t("div",Pe,[e[10]||(e[10]=t("strong",null,"Palette",-1)),t("div",Me,[(s(!0),i(M,null,N(O(V),(a,y)=>(s(),i("button",{key:a.name,type:"button",disabled:l.value,"aria-pressed":f.value===y,onClick:P=>L("palette",y)},[t("span",{class:"swatch","aria-hidden":"true",style:ne({background:a.second})},null,4),B(c(a.name),1)],8,Ne))),128))])]),t("div",Re,[t("button",{type:"button",disabled:l.value,onClick:e[6]||(e[6]=a=>L("phase",(w.value+31)%360))},"Shift phase",8,Ae),t("button",{type:"button",onClick:e[7]||(e[7]=a=>I(v.value))},"Reset")]),t("div",De,[l.value?(s(),i("button",{key:0,type:"button",onClick:$},"Stop")):(s(),i("button",{key:1,type:"button",class:"draw",onClick:e[8]||(e[8]=a=>{n.value="art",q()})},"Draw artwork")),(o=m.value)!=null&&o.scripted&&!l.value?(s(),i("button",{key:2,type:"button","aria-pressed":F.value,onClick:e[9]||(e[9]=a=>{n.value="art",F.value=!F.value})},c(F.value?"Disable SVG scripts":"Enable SVG scripts"),9,Ie)):_("",!0)]),l.value?(s(),i("p",Ue,"Running "+c(r.value.engine==="xslt"?"XSLT":"XQuery")+"…",1)):_("",!0),k.value?(s(),i("p",Oe,c(k.value),1)):_("",!0)])])])}}}),ze=oe(Qe,[["__scopeId","data-v-40cf9de4"]]),Ze=JSON.parse('{"title":"SVG art studio","description":"Make generative SVG art with XQuery and XSLT. Change palettes, reshape patterns, and light up an interactive firefly garden.","frontmatter":{"title":"SVG art studio","aside":false,"sidebar":false,"description":"Make generative SVG art with XQuery and XSLT. Change palettes, reshape patterns, and light up an interactive firefly garden."},"headers":[],"relativePath":"playground/visualize.md","filePath":"playground/visualize.md"}'),je={name:"playground/visualize.md"},He=Object.assign(je,{setup(G){return(v,r)=>(s(),i("div",null,[r[0]||(r[0]=t("div",{class:"visualize-page"},[t("p",null,[t("a",{href:"/playground/"},"← Playground")]),t("h1",{id:"svg-art-studio",tabindex:"-1"},[B("SVG art studio "),t("a",{class:"header-anchor",href:"#svg-art-studio","aria-label":'Permalink to "SVG art studio"'},"​")]),t("p",null,[B("Print a rosette from a single petal, draw a tide from waves, or make a quilt from a single tile. Change the palette, repeat a motif, and shift the phase to see what the program does. In "),t("strong",null,"Firefly garden"),B(", enable SVG scripts and tap the lights to wake them up.")])],-1)),W(ze),r[1]||(r[1]=le(`<h2 id="open-up-an-artwork" tabindex="-1">Open up an artwork <a class="header-anchor" href="#open-up-an-artwork" aria-label="Permalink to &quot;Open up an artwork&quot;">​</a></h2><ul><li><strong>Petal press</strong> uses the XQuery helper <code>local:petal()</code> to turn an angle and a color into a new <code>&lt;use&gt;</code> element. Every petal points to the same path in <code>&lt;defs&gt;</code>. Try doubling the rotation in the call to <code>local:petal()</code>.</li><li><strong>Signal tide</strong> uses <code>local:wave()</code> to sample two waves and join the points into SVG path commands. Change a multiplier inside the sine or cosine call and watch the contours move. <a href="/reference/math/sin">math:sin</a> · <a href="/reference/math/cos">math:cos</a></li><li><strong>Patchwork</strong> passes each tile’s position and rotation to an XSLT named template. Change the arc or replace it with a different SVG path and draw the quilt again. <a href="/reference/xslt-reference/call-template">xsl:call-template</a></li><li><strong>Firefly garden</strong> generates focusable SVG groups with XQuery. The finished SVG contains JavaScript that listens for clicks and key presses, toggles a CSS class, and updates <code>aria-pressed</code>. Choose <strong>Edit XQuery</strong> to change the script, redraw the artwork, and enable SVG scripts again. The script runs inside an isolated frame after you enable it.</li></ul><p><strong>Edit XML</strong> changes the input, <strong>Edit XQuery</strong> or <strong>Edit XSLT</strong> changes the program, and <strong>Generated SVG</strong> shows the finished document you can copy.</p><h2 id="choose-what-your-query-returns" tabindex="-1">Choose what your query returns <a class="header-anchor" href="#choose-what-your-query-returns" aria-label="Permalink to &quot;Choose what your query returns&quot;">​</a></h2><p>The shared result viewer enables a view based on the shape of the result. You can try these shapes by editing a query in the playground. <a href="/playground/kubernetes">Kubernetes CI playground</a> · <a href="/playground/">Estonia playground</a></p><table tabindex="0"><thead><tr><th>View</th><th>What your program returns</th></tr></thead><tbody><tr><td>Table</td><td>An array of maps. Each map supplies a row.</td></tr><tr><td>Chart</td><td>Rows with a string <code>label</code> and numeric <code>value</code> for bars, or numeric <code>x</code> and <code>y</code> for a scatter or line chart. Add a <code>label</code> to name a point. Charts accept up to 200 rows.</td></tr><tr><td>Map</td><td>Rows with numeric <code>longitude</code> and <code>latitude</code> (or <code>lon</code> and <code>lat</code>), or GeoJSON geometries, features, or a feature collection. The map fits the returned coordinates. Results outside the Estonia background use a coordinate grid.</td></tr><tr><td>Graph</td><td>A map with <code>type</code> set to <code>Graph</code>, a <code>nodes</code> array, and an <code>edges</code> array. Use unique string node IDs and reference those IDs from edges. Graphs accept up to 80 nodes and 300 edges.</td></tr><tr><td>SVG</td><td>One SVG root element in the <code>http://www.w3.org/2000/svg</code> namespace. Use a <code>viewBox</code> for sizing and add a <code>title</code> to describe the image. The preview runs in browser image mode.</td></tr></tbody></table><h3 id="describe-a-relationship-with-a-graph" tabindex="-1">Describe a relationship with a graph <a class="header-anchor" href="#describe-a-relationship-with-a-graph" aria-label="Permalink to &quot;Describe a relationship with a graph&quot;">​</a></h3><p>This small example uses the same shape as <strong>Run–test graph</strong> in the Kubernetes playground. A node’s optional <code>group</code> places it with related nodes. Use <code>caption</code> for a short label in the diagram and <code>label</code> for the full name. An edge’s optional <code>label</code> describes the connection, and <code>alert: true</code> highlights it.</p><div class="language-xquery vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">xquery</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">map {</span></span>
<span class="line"><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">  &quot;type&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;Graph&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">,</span></span>
<span class="line"><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">  &quot;nodes&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: [</span></span>
<span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">    map { </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;id&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;run-1&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">, </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;label&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;05:57 UTC&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">, </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;group&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;Runs&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;"> },</span></span>
<span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">    map { </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;id&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;quota&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">, </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;label&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;ResourceQuota&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">, </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;group&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;Tests&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;"> }</span></span>
<span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">  ],</span></span>
<span class="line"><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">  &quot;edges&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: [</span></span>
<span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">    map { </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;source&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;run-1&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">, </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;target&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;quota&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">, </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;label&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;failed&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">, </span><span style="--shiki-light:#032F62;--shiki-dark:#9ECBFF;">&quot;alert&quot;</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">: </span><span style="--shiki-light:#6F42C1;--shiki-dark:#B392F0;">true</span><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">() }</span></span>
<span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">  ]</span></span>
<span class="line"><span style="--shiki-light:#24292E;--shiki-dark:#E1E4E8;">}</span></span></code></pre></div><p><a href="/reference/xquery">XQuery guide</a> · <a href="/reference/xslt">XSLT guide</a></p>`,10))]))}});export{Ze as __pageData,He as default};
