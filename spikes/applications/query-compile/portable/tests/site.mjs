import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
import {audit} from "../../../boundary-compile/examples/links/site.mjs";
const [build,site,origin,baseline] = process.argv.slice(2);
const {run} = await import(pathToFileURL(resolve(build,"app.mjs")));
const actual = await audit(site,origin,keys => ({
  checkPage(source,rows) {
    const links = rows.map(({ordinal,href,target}) => ({at:ordinal,href,target}));
    return run({keys,source,links},2097152).map(row => ({...row,ordinal:row.at}));
  }
}),new URL("../../../sitemap-link-checker/",import.meta.url));
assert.deepEqual(actual,JSON.parse(readFileSync(baseline,"utf8")));
console.log(actual.htmlSources+" pages, "+actual.internalPageLinks+" internal links, "+actual.missing.length+" ordered findings agree");
