"""Rebuild all portable applications and run independent differential checks."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
from check import APPS,COMPILER,REF,SCRATCH,SXML,TEST,cases,check,execute,make
from check import build_stateful_references
import documents
import reader
import variation

def run(*cmd,**kwargs):subprocess.run(list(map(str,cmd)),check=True,**kwargs)

def suite(site,baseline):
    build=COMPILER/'build/portable'
    guest=SCRATCH/'codemode/portable'
    stateful={'stream':REF/'h2/portable/stream','protocol':REF/'h2/portable/protocol',
              'evaluator':guest/'evaluator','source':guest/'source'}
    for app in [*APPS.values(),*stateful.values(),REF/'dwarf/portable/reader']:
        execute([SXML,'validate','--schema='+str(COMPILER/'portable/application.xsd'),app/'app.xml'])
    with tempfile.TemporaryDirectory() as tmp:
        work=Path(tmp)
        for name,inputs in cases().items():
            check(name,inputs,build/name,work)
        citations=work/'citations-reference'
        run(REF/'compile',REF/'citations','--target','js','--out',citations)
        run('node',TEST/'existing.mjs',build,citations/'js/citations.js',input=json.dumps(cases()).encode())
        documents.suite(work)
        variation.suite(work)
        for name,app in stateful.items(): make(app,build/name)
        build_stateful_references()
        run('node',TEST/'stream.mjs',build/'stream')
        run('node',TEST/'protocol.mjs',build/'protocol')
        run('node',TEST/'guest.mjs',build/'evaluator',build/'source')
        run('node',TEST/'limits.mjs',build/'source')
        reader.suite(work)
    if site:
        run('node',TEST/'site.mjs',build/'links',site,'https://sxml.tinyactors.dev',baseline)

if __name__=='__main__':
    args=argparse.ArgumentParser()
    args.add_argument('--site',type=Path,help='offline SXML website directory')
    args.add_argument('--baseline',type=Path,help='previous site audit JSON')
    opt=args.parse_args()
    if bool(opt.site)!=bool(opt.baseline): args.error('supply both --site and --baseline')
    suite(opt.site,opt.baseline)
