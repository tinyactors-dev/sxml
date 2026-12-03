"""Stage an iXML reader and a small syntax-directed XSLT into a freestanding machine."""
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import tempfile
from xml.etree import ElementTree as XML

HERE = Path(__file__).parent.resolve()
XSL = '{http://www.w3.org/1999/XSL/Transform}'
SIMPLE = {'eq','get','not','append','includes','size','array','record','put','done','unique'}
NAMED = {'load','bind','const','store','str','int','request'}
GROUPS = {'code','when','repeat','foreach','scope','if-null','collect','select'}
EXPORTS = ('configure_memory','start','resume','deny','port','out_size','error','location','remaining','ticket','tool_at','tool_len')


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def quoted(s):
    return '"' + ''.join(f'\\x{x:02x}' for x in s.encode('ascii')) + '"'


def check_progress(grammar):
    """Reject recursive descent through a nullable prefix and empty repetitions."""
    rules = {rule.attrib['name']: rule for rule in grammar}
    nullable = set()

    def empty(n):
        if n.tag in ('rule','alts'):
            return any(empty(c) for c in n)
        if n.tag == 'alt':
            return all(empty(c) for c in n)
        if n.tag == 'nonterminal':
            require(n.get('name') in rules, 'unknown grammar rule '+str(n.get('name')))
            return n.get('name') in nullable
        if n.tag in ('option','repeat0'):
            return True
        if n.tag == 'repeat1':
            return empty(n[0])
        return n.tag == 'literal' and n.get('string') == ''

    while True:
        updated = {name for name, rule in rules.items() if empty(rule)}
        if updated == nullable:
            break
        nullable = updated
    for op in grammar.iter():
        if op.tag in ('repeat0','repeat1'):
            require(len(op)==1 and not empty(op[0]), 'nullable repetition in grammar')

    def leading(n):
        if n.tag == 'nonterminal':
            yield n.attrib['name']
        elif n.tag in ('alt','alts','rule','option','repeat0','repeat1'):
            for c in n:
                yield from leading(c)
                if n.tag == 'alt' and not empty(c):
                    break
    visited, active = set(), set()
    def visit(name):
        require(name not in active, 'left-recursive grammar rule '+name)
        if name in visited:
            return
        active.add(name)
        for child in leading(rules[name]):
            visit(child)
        active.remove(name)
        visited.add(name)
    for name in rules:
        visit(name)


def grammar_tables(root):
    rules = {r.attrib['name']: i for i,r in enumerate(root)}
    require(root.tag == 'ixml' and len(rules) == len(root) and all(r.tag == 'rule' for r in root),
            'expected an iXML grammar with unique rules')
    check_progress(root)
    rows, edges, classes = [], [], []
    def visit(n):
        kind = n.tag
        value = count = 0
        data = '0'
        kids = list(n)
        if kind in ('rule','alt','alts','option','repeat0','repeat1'):
            require(set(n.attrib) <= ({'name','mark'} if kind=='rule' else set()), 'unsupported grammar attributes')
            require(n.get('mark') in (None,'-'), 'expected inline or ordinary rule')
            indices = [visit(c) for c in kids]
            if kind in ('option','repeat0','repeat1'):
                require(len(kids)==1,'expected unary grammar operator')
            if kind=='rule':
                kind = 'alts'
            value,count = len(edges), len(indices)
            edges.extend(indices)
        elif kind == 'nonterminal':
            require(set(n.attrib)=={'name'}, 'nonterminal marks outside profile')
            value = rules[n.attrib['name']]
        elif kind == 'literal':
            require(set(n.attrib) <= {'tmark','string'} and n.get('tmark') in (None,'-'), 'unsupported literal')
            s = n.attrib['string']
            data,count = quoted(s), len(s)
        elif kind == 'inclusion':
            require(set(n.attrib) <= {'tmark'} and n.get('tmark') in (None,'-'),'unsupported character class')
            value,count = len(classes),len(kids)
            def point(s):
                return int(s[1:],16) if s.startswith('#') else ord(s)
            for m in kids:
                a=m.attrib
                if set(a)=={'from','to'}:
                    lo,hi=point(a['from']),point(a['to'])
                elif set(a)=={'hex'}:
                    lo=hi=int(a['hex'],16)
                elif set(a)=={'string'}:
                    lo=hi=ord(a['string'])
                else:
                    raise ValueError('unsupported iXML class member')
                require(m.tag=='member' and 0<=lo<=hi<=127,'expected ASCII character range')
                classes.append(f'{{{lo},{hi}}}')
        else:
            raise ValueError('unsupported iXML production '+kind)
        idx = len(rows)
        rows.append(f'{{G_{kind.upper()}, {value}, {count}, (const unsigned char *){data}}}')
        return idx
    starts = [visit(r) for r in root]
    def table(type_, name, values):
        return f'static const {type_} {name}[] = {{\n' + ',\n'.join(map(str, values)) + '\n};\n'
    code = (table('struct production','grammar',rows) + table('int','edge',edges)
            + table('struct range','ranges',classes or ['{0,0}']) + table('int','roots',starts)
            + table('int','visible',[int(r.get('mark')!='-') for r in root]))
    return rules,code


def lower_stylesheet(sheet, grammar, rules):
    source = []
    def add(level, s):
        source.append('    '*level+s)
    def capture(n, attr, ctx):
        m = re.fullmatch(r'\{([A-Za-z][A-Za-z0-9_-]*)\}', n.attrib[attr])
        require(m and m[1] in rules, 'expected a direct-child string capture')
        r=grammar[rules[m[1]]]
        require(all(p.tag in ('rule','alt','alts','option','repeat0','repeat1','literal','inclusion','member')
                    and not p.get('tmark') for p in r.iter()), 'capture must be a lexical leaf')
        return f'lexeme({ctx}, {rules[m[1]]})'
    def body(nodes, ctx, depth):
        for n in nodes:
            require(not (n.text or '').strip() and not (n.tail or '').strip(), 'literal stylesheet text outside profile')
            t=n.tag
            if t in (XSL+'apply-templates', XSL+'for-each'):
                require(set(n.attrib) <= {'select'},'unsupported selection attributes')
                sel=n.get('select','*')
                if sel=='.' and t==XSL+'apply-templates':
                    require(not len(n),'apply-templates takes no body')
                    add(depth,f'lower({ctx});')
                else:
                    require(sel=='*' or sel in rules,'expected a child selector')
                    v=f'n{depth}'
                    add(depth,f'for (int {v}={ctx}+1; {v}<nodes[{ctx}].after; {v}=nodes[{v}].after) {{')
                    if sel!='*':
                        add(depth+1,f'if (nodes[{v}].rule != {rules[sel]}) continue;')
                    if t==XSL+'apply-templates':
                        require(not len(n),'apply-templates takes no body')
                        add(depth+1,f'lower({v});')
                    else:
                        body(n,v,depth+1)
                    add(depth,'}')
                continue
            require(t in SIMPLE|NAMED|GROUPS|{'guard'},'unsupported machine instruction '+t)
            attr = 'value' if t in ('str','int') else 'name'
            require(set(n.attrib)==({attr} if t in NAMED|{'foreach','collect','select'} else set()),'wrong operands for '+t)
            require(t in GROUPS or not len(n),'expected leaf instruction '+t)
            if t in SIMPLE:
                add(depth,f'emit(OP_{t.upper()}, 0);')
            elif t in NAMED:
                operand=capture(n,attr,ctx)
                if t in ('bind','const'):
                    add(depth,f'emit(OP_STORE, declare({operand}, {int(t=="const")}));')
                elif t in ('load','store'):
                    add(depth,f"emit(OP_{t.upper()}, resolve({operand}, {int(t=='store')}));")
                elif t=='int':
                    add(depth,f'emit(OP_CONST, integer_literal({operand}));')
                elif t in ('request','str'):
                    op='REQUEST' if t=='request' else 'CONST'
                    add(depth,f'emit(OP_{op}, string_value({operand}));')
            elif t=='guard':
                raise ValueError('guard outside repeat')
            elif t=='code':
                body(n,ctx,depth)
            else:
                add(depth,'{')
                if t=='scope':
                    add(depth+1,'enter_scope();')
                    body(n,ctx,depth+1)
                    add(depth+1,'leave_scope();')
                elif t=='when':
                    add(depth+1,'int skip = emit(OP_FALSE_JUMP, 0);')
                    body(n,ctx,depth+1)
                    add(depth+1,'code[skip].arg = used_code;')
                elif t=='if-null':
                    add(depth+1,'int skip = emit(OP_PRESENT_JUMP, 0);')
                    body(n,ctx,depth+1)
                    add(depth+1,'code[skip].arg = used_code;')
                elif t=='repeat':
                    guards=[i for i,c in enumerate(n) if c.tag=='guard' and not c.attrib and not len(c)]
                    require(len(guards)==1,'repeat requires one guard')
                    add(depth+1,'int top = used_code;')
                    body(list(n)[:guards[0]],ctx,depth+1)
                    add(depth+1,'int skip = emit(OP_FALSE_JUMP, 0);')
                    body(list(n)[guards[0]+1:],ctx,depth+1)
                    add(depth+1,'emit(OP_JUMP, top); code[skip].arg = used_code;')
                elif t in ('foreach','select','collect'):
                    add(depth+1,'enter_scope();')
                    add(depth+1,f'int slot = declare({capture(n,attr,ctx)}, 0);')
                    add(depth+1,'emit(OP_ITER, 0);')
                    if t!='foreach':
                        add(depth+1,'emit(OP_ARRAY, 0);')
                    add(depth+1,'int top = emit(OP_NEXT, 0); code[top].slot = slot;')
                    body(n,ctx,depth+1)
                    if t=='select':
                        add(depth+1,'int skip = emit(OP_FALSE_JUMP, 0); emit(OP_LOAD, slot);')
                    if t!='foreach':
                        add(depth+1,'emit(OP_APPEND, 0);')
                    if t=='select':
                        add(depth+1,'code[skip].arg = used_code;')
                    add(depth+1,'emit(OP_JUMP, top); code[top].arg = used_code; leave_scope();')
                add(depth,'}')
    require(sheet.tag==XSL+'stylesheet' and sheet.attrib=={'version':'3.0'},'unsupported stylesheet header')
    add(0,'static void lower(int node) {')
    add(1,'int prior = here; charge(1); here = nodes[node].start;')
    add(1,'switch (nodes[node].rule) {')
    seen=set()
    for tpl in sheet:
        if tpl.tag==XSL+'output' and tpl.attrib=={'method':'xml','omit-xml-declaration':'yes'}:
            continue
        name=tpl.get('match')
        require(tpl.tag==XSL+'template' and set(tpl.attrib)=={'match'} and name in rules and name not in seen,
                'expected unique named template matches')
        seen.add(name)
        add(1,f'case {rules[name]}: /* {name} */')
        body(tpl,'node',2)
        add(2,'break;')
    add(1,'default: fail(E_LOWER);')
    add(1,'}')
    add(1,'here = prior;')
    add(0,'}')
    return '\n'.join(source)


def stage_control(path, stage, sxml):
    # All inputs to this module function have a finite domain. Ask the actual
    # XQuery implementation for every result and erase the interpreter.
    phases = ('new','running','waiting','done','failed')
    signals = ('start','effect','grant','deny','return')
    permitted = {('new','start'):('running','initialize'),
                 ('running','effect'):('waiting','yield'),
                 ('waiting','grant'):('running','accept'),
                 ('waiting','deny'):('failed','refuse'),
                 ('running','return'):('done','publish')}
    def seq(strings):
        return '(' + ','.join('"'+s+'"' for s in strings) + ')'
    query = stage/'control.xq'
    query.write_text(f'import module namespace c="urn:sxml:machine:control" at "{path.as_uri()}";\n'
                     f'<table>{{for $p in {seq(phases)}, $s in {seq(signals)} '
                     'return exactly-one(c:step($p,$s))}</table>')
    xml = stage/'transitions.xml'
    xml.write_bytes(sp.check_output([sxml,'xquery',query]))
    sp.run([sxml,'validate','--schema='+str(HERE/'control.xsd'),xml],check=True)
    table=XML.parse(xml).getroot()
    rows=[]
    for i,phase in enumerate(phases):
        cells=[]
        for j,signal in enumerate(signals):
            cell=table[i*len(signals)+j]
            result=(cell.get('phase'),cell.get('action'))
            # Reject/refuse are always safe; effectful actions require their
            # specific incoming phase, signal and resulting phase.
            require(result in ((phase,'reject'),('failed','refuse'),permitted.get((phase,signal))),
                    f'invalid capability transition for {phase}/{signal}')
            cells.append('{'+str(phases.index(result[0]))+', A_'+result[1].upper()+'}')
        rows.append('{'+', '.join(cells)+'}')
    (stage/'control.h').write_text('static const struct move moves[5][5] = {\n'+',\n'.join(rows)+'\n};\n')


def build(app, dest, target):
    require(target=='wasm','the resumable machine profile targets core Wasm')
    manifest=XML.parse(app).getroot()
    require(manifest.tag=='machine-application' and set(manifest.attrib)=={'input','grammar','stylesheet','control'},
            'invalid machine-application')
    globals_ = []
    labels = {manifest.attrib['input']}
    for c in manifest:
        require(c.tag=='constant' and set(c.attrib)=={'name','value'} and not len(c)
                and c.get('value') in ('true','false','null') and c.get('name') not in labels,
                'invalid or duplicate manifest constant')
        labels.add(c.get('name'))
        lit=quoted(c.get('name'))
        globals_.append(f'slots[declare((struct span){{(const unsigned char*){lit},sizeof({lit})-1}},1)] = V_{c.get("value").upper()};')
    grammar_path=app.parent/manifest.attrib['grammar']
    sheet_path=app.parent/manifest.attrib['stylesheet']
    sxml=os.environ.get('SXML','sxml')
    meta=sp.check_output([sxml,'xquery','--param=grammar='+str(grammar_path),HERE/'grammar.xq'])
    grammar=XML.fromstring(meta)
    rules,tables=grammar_tables(grammar)
    visitor=lower_stylesheet(XML.parse(sheet_path).getroot(),grammar,rules)
    with tempfile.TemporaryDirectory() as tmp:
        stage=Path(tmp)
        (stage/'grammar.h').write_text(tables)
        (stage/'lower.h').write_text(visitor)
        (stage/'input.h').write_text('#define INPUT_NAME '+quoted(manifest.attrib['input'])+'\n')
        (stage/'globals.h').write_text('\n'.join(globals_))
        stage_control(app.parent/manifest.attrib['control'], stage, sxml)
        args=[os.environ.get('ZIG','zig'),'cc','-target','wasm32-freestanding','-std=c17','-O2',
              '-Wl,--strip-all','-Wall','-Wextra','-Werror','-ffreestanding','-fno-builtin','-nostdlib','-I',stage,
              '-Wl,--no-entry','-Wl,--export-memory','-Wl,-z,stack-size=131072',
              '-Wl,--initial-memory=2097152','-Wl,--max-memory=8388608',
              *['-Wl,--export='+n for n in EXPORTS], HERE/'machine.c','-o',stage/'machine.wasm']
        sp.run(args,check=True)
        dest.mkdir(exist_ok=True,parents=True)
        for name in ('machine.wasm','grammar.h','lower.h','transitions.xml'):
            shutil.copyfile(stage/name,dest/name)
    print(dest)
