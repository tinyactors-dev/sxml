import{C as o,o as n,c as s,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"Node set operators","description":"","frontmatter":{"title":"Node set operators"},"headers":[],"relativePath":"reference/xpath-reference/node-sets.md","filePath":"reference/xpath-reference/node-sets.md"}'),i={name:"reference/xpath-reference/node-sets.md"},m=Object.assign(i,{setup(l){const a={engine:"xpath",program:`declare namespace svg = "http://www.w3.org/2000/svg";
string(((/svg:svg/svg:symbol[@id="check"] | /svg:svg/svg:symbol[@id="warning"]) except /svg:svg/svg:symbol[last()])/@id)`,inputXml:`<svg xmlns="http://www.w3.org/2000/svg">
  <symbol id="search" viewBox="0 0 24 24">
    <path fill="currentColor"
      d="M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z"/>
  </symbol>
  <symbol id="check" viewBox="0 0 24 24">
    <path fill="currentColor" d="m3 12 2-2 5 5L19 6l2 2-11 11z"/>
  </symbol>
  <symbol id="warning" viewBox="0 0 24 24">
    <path fill="#f97316" fill-rule="evenodd"
      d="M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z"/>
  </symbol>
</svg>
`,method:"text"};return(c,e)=>{const r=o("BookExercise");return n(),s("div",null,[e[0]||(e[0]=t('<h1 id="node-set-operators" tabindex="-1">Node set operators <a class="header-anchor" href="#node-set-operators" aria-label="Permalink to &quot;Node set operators&quot;">​</a></h1><p>Combine nodes by identity and return them in document order.</p><h2 id="syntax" tabindex="-1">Syntax <a class="header-anchor" href="#syntax" aria-label="Permalink to &quot;Syntax&quot;">​</a></h2><table tabindex="0"><thead><tr><th>Syntax</th><th>Behavior</th></tr></thead><tbody><tr><td><code>union, |</code></td><td>Return every node from either operand, once.</td></tr><tr><td><code>intersect</code></td><td>Return nodes in both operands.</td></tr><tr><td><code>except</code></td><td>Return nodes in the left operand that are absent from the right.</td></tr></tbody></table><h2 id="try-it" tabindex="-1">Try it <a class="header-anchor" href="#try-it" aria-label="Permalink to &quot;Try it&quot;">​</a></h2>',5)),d(r,{config:a,expanded:""}),e[1]||(e[1]=t('<details class="details custom-block"><summary>Expected result</summary><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>check</span></span></code></pre></div></details><p><a href="https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-sequence-expressions" target="_blank" rel="noreferrer">Section in the XPath 4.0 draft</a></p><p><a href="/reference/xpath-reference/">Back to the XPath language reference</a></p>',3))])}}});export{p as __pageData,m as default};
