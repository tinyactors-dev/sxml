import {execFileSync} from "node:child_process";
import {fileURLToPath} from "node:url";
import {mkdtempSync, readFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join, resolve} from "node:path";
import {instantiate} from "../build/citations/js/citations.js";

const sheet = fileURLToPath(new URL("../citations/document.xsl", import.meta.url));
const work = mkdtempSync(join(tmpdir(),"citation-input-"));
let document;
try {
  const file = join(work,"observations.json");
  execFileSync(process.env.SXML || "sxml",["transform","--output="+file,sheet,resolve(process.argv[2])],{stdio:"inherit"});
  document = JSON.parse(readFileSync(file,"utf8"));
} finally { rmSync(work,{recursive:true,force:true}); }
const {catalog} = await instantiate({});
const index = new catalog.Bibliography();
try {
  const findings = [...index.define(document.definitions), ...index.resolve(document.citations)];
  console.log(JSON.stringify(findings, null, 2));
  if (findings.length) process.exitCode = 1;
} finally {
  index[Symbol.dispose]();
}
