"""Resolve run-time names through casts and captured functions in different scopes."""
from pathlib import Path
import tempfile
from coverage import BIND,compare
from check import make,targets

prolog='''declare namespace p="urn:outer";
declare default element namespace "urn:default";
declare function local:describe($q as xs:QName?) {
    if (empty($q)) then 'empty' else expanded-QName($q) || ' ' || string($q)
};'''
query=prolog+BIND+'''
let $v := $s?1, $f := parse-QName#1
return (
  try {local:describe(parse-QName($v))} catch * {string($err:code)},
  try {local:describe($f($v))} catch * {string($err:code)},
  try {local:describe(xs:QName($v))} catch * {string($err:code)},
  $v castable as xs:QName, () castable as xs:QName?, (1,2) castable as xs:QName,
  <inside xmlns:p="urn:inside">{
      try {local:describe($v cast as xs:QName)} catch * {string($err:code)},
      try {local:describe(parse-QName($v))} catch * {string($err:code)}
  }</inside>/string(),
  local:describe(parse-QName(())),local:describe(xs:QName(()))
) ! string(.)'''
with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'lexical-qnames',query,[[x] for x in ('p:x','local',' Q{urn:one  two}p:x ',
        'Q{}x','Q{}p:x','xml:lang','xs:int','unknown:x','p:','::','a:b:c','Q{no','Q{a{b}x','α名')])
    # DECISIONS.md records an SXML limitation for xs:QName#1. Check the
    # lexical namespace of the reference independently, including a function
    # that escapes its declaring scope and is applied with another binding.
    app=Path(tmp)/'references';app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><query source="q.xq"/></application>')
    (app/'q.xq').write_text('''declare namespace p="urn:module"; declare variable $s external;
      let $f := xs:QName#1
      return (namespace-uri-from-QName($f($s)), <r xmlns:p="urn:child">{
        namespace-uri-from-QName(xs:QName#1($s)),namespace-uri-from-QName(parse-QName#1($s)),
        namespace-uri-from-QName($f($s))}</r>) ! string(.)''')
    make(app,app/'out','checked')
    assert targets(app/'out',['p:x'])==[['urn:module','urn:child urn:child urn:module']]
