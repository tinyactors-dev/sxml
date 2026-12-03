// Offline VitePress adapter. Input parsing uses SXML; the checker receives typed navigation records.
import {execFileSync} from "node:child_process";
import {closeSync,mkdtempSync,openSync,readFileSync,readdirSync,rmSync} from "node:fs";
import {join,resolve} from "node:path";
import {tmpdir} from "node:os";
import {fileURLToPath,pathToFileURL} from "node:url";


function files(dir, path = "") {
  return readdirSync(dir,{withFileTypes:true}).flatMap(f => {
    const url = path + "/" + encodeURIComponent(f.name), file = join(dir,f.name);
    return f.isDirectory() ? files(file,url) : f.isFile() ? [{url,file}] : [];
  });
}
export async function audit(dir,site,createChecker,queryBase=import.meta.url) {
  if (!createChecker) {
    const {instantiate} = await import("../js/links.js");
    const {api} = await instantiate({});
    createChecker = keys => new api.Checker(keys);
  }
  const root = resolve(dir), origin = new URL(site).origin;
  const temp = mkdtempSync(join(tmpdir(),"wit-site-"));
  function read(query, arg) {
    const output = join(temp,"read.json");
    const fd = openSync(output,"w");
    try {
      execFileSync(process.env.SXML || "sxml",["xquery",arg,fileURLToPath(new URL(query,queryBase))],
                   {stdio:["ignore",fd,"inherit"]});
    } finally { closeSync(fd); }
    return JSON.parse(readFileSync(output,"utf8"));
  }
  let checker;
  try {
    const keys = new Set(read("./sitemap.xq","--context-item="+join(root,"sitemap.xml")).map(loc => {
      const url = new URL(loc);
      if (url.origin !== origin) throw Error("unexpected sitemap origin");
      return origin + url.pathname;
    }));
    checker = createChecker([...keys]);
    const all = files(root).sort((a,b)=>a.url < b.url ? -1 : a.url > b.url ? 1 : 0);
    const assets = new Set(all.filter(f=>!f.url.endsWith(".html")).map(f=>origin+f.url));
    const sources = new Set(), missing = [], invalid = [];
    let checked = 0, pages = 0;
    for (const {file,url} of all.filter(f=>f.url.endsWith(".html"))) {
      pages++;
      const clean = origin + url.slice(0,url.endsWith("/index.html") ? -10 : -5);
      const source = keys.has(clean) ? clean : origin + url;
      sources.add(source);
      const page = read("./links.xq","--param=input="+file);
      const base = page.base === null ? null : URL.parse(page.base,source);
      const from = base && !["javascript:","data:"].includes(base.protocol) ? base : source;
      const records = [];
      for (const {at,href} of page.links) {
        const to = URL.parse(href,from);
        if (!to) { invalid.push({source,at,href}); continue; }
        if (!["http:","https:"].includes(to.protocol) || to.origin !== origin) continue;
        const target = origin + to.pathname;
        if (target === source || (assets.has(target) && !keys.has(target))) continue;
        records.push({ordinal:at,href,target});
      }
      checked += records.length;
      for (const finding of checker.checkPage(source,records)) {
        missing.push({source:finding.source,at:finding.ordinal,href:finding.href,target:finding.target});
      }
    }
    return {sitemapPages:keys.size,htmlSources:pages,internalPageLinks:checked,missing,invalid,unreadPages:[...keys].filter(k=>!sources.has(k))};
  } finally {
    checker?.[Symbol.dispose || Symbol.for("dispose")]?.();
    rmSync(temp,{recursive:true,force:true});
  }
}
if (process.argv[1] && pathToFileURL(resolve(process.argv[1])).href === import.meta.url) {
  const report = await audit(process.argv[2],process.argv[3]);
  console.log(JSON.stringify(report,null,2));
  if (report.missing.length || report.invalid.length || report.unreadPages.length) process.exitCode = 1;
}
