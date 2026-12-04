"""Run full protocol, guest evaluator and DWARF regressions on checked IR."""
import argparse
import subprocess as sp
from pathlib import Path
import tempfile
from check import COMPILER, REF, SCRATCH, TEST, make
import reader

def suite(work,frontend="checked"):
    from check import build_stateful_references
    build_stateful_references()
    out=COMPILER/'build'/('checked' if frontend=='checked' else 'portable')
    for name in ('stream','protocol','evaluator','source'):
        app=(REF/'h2' if name in ('stream','protocol') else SCRATCH/'codemode')/'portable'/name
        if name=='source':app=SCRATCH/'codemode'
        if name=='protocol':app=SCRATCH/'h2-parser'
        make(app,out/name,frontend)
        if name in ('stream','protocol'):
            args=['node',TEST/(name+'.mjs'),out/name]
            if name=='stream':args.append('131072')
            if name=="protocol":args.append("1048576")
            sp.run(args,check=True)
    sp.run(['node',TEST/'guest.mjs',out/'evaluator',out/'source'],check=True)
    sp.run(['node',TEST/'limits.mjs',out/'source'],check=True)
    reader.suite(work,frontend)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--frontend',choices=('auto','checked'),default='checked')
    options=parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:suite(Path(tmp),options.frontend)
