"""Link closed, XML-toolkit-authored library functions into checked XQuery or XSLT."""
from pathlib import Path
from .frontend import need
from .modules import checked_query

# The executable definitions and their supporting functions live in these
# XQuery modules. Function arities come from SXML's checked module.
PROVIDERS = {
    ('fn', 'build-uri'): 'uris',
    ('fn', 'serialize'): 'serialization',
    ('serialization-internal', 'serialize-profile'): 'serialization',
    ('serialization-internal', 'serialize-json'): 'serialization',
    ('fn', 'xml-to-json'): 'json-xml',
    ('fn', 'path'): 'paths',
    ('fn', 'format-integer'): 'integer-pictures',
    ('fn', 'pad-string'): 'strings',
    ('fn', 'trim-space'): 'strings',
    ('fn', 'transitive-closure'): 'graph',
    ('xslt-private', 'vacuous'): 'conditional-content',
    ('xslt-private', 'remove-deemed-empty'): 'conditional-content',
}


def link(unit, frontend, work):
    from .serialization import select
    select(unit)
    wanted = {}
    for n in unit.iter():
        namespace = n.get('namespace')
        name = n.get('builtin', n.get('name'))
        provider = PROVIDERS.get((namespace, name))
        if provider is not None:
            arity = int(n.get('arity', len(n)))
            wanted.setdefault(provider, {})[name, arity] = namespace
    if any(n.get('builtin',n.get('name'))=='json-to-xml' and n.get('namespace')=='fn' for n in unit.iter()):
        wanted.setdefault('json-xml',{})['json-document',2]='json-internal'
    from .durations import needed
    from .calendar_values import needed as calendar_needed
    if any(calendar_needed(n) for n in unit.iter()):
        wanted['calendar']={(name,arity):'calendar-internal' for name,arity in
                            [('calendar-parse',2),('calendar-value',6),('clock-part',2),('days',2),('calendar-shift',8),('adjust-zone',4),('unix-time',1)]}
    calendar_math = 'calendar' in wanted and any(n.get('op') in ('subtract','add') for n in unit.iter())
    if calendar_math or any(needed(n) or n.get('builtin', n.get('name','')).startswith('timezone-from-') for n in unit.iter()):
        wanted['durations']={(name,arity):'duration-internal' for name,arity in
                             [('duration-parse',2),('duration-value',3),('duration-part',3),('duration-scale',5),('duration-seconds',1),('seconds-nanos',1)]}
    for provider, overloads in wanted.items():
        uri = 'urn:sxml:compiler:standard:' + provider
        file = Path(__file__).parent/'standard'/(provider+'.xqm')
        driver = work/('standard-'+provider+'.xq')
        driver.write_text(f'import module namespace std="{uri}" at "{file.as_uri()}"; ()')
        sources = {path.as_uri(): path for path in file.parent.glob('*.xqm')}
        library = checked_query(frontend, driver, sources)
        attach(unit, library, uri, overloads)


def attach(unit, library, uri, wanted):
    available = {f.get('id'):f for f in library.findall('function') if f.get('uri')}
    pending = [idx for idx,f in available.items() if f.get('uri') == uri and (f.get('name'), int(f.get('arity'))) in wanted]
    used = set()
    while pending:
        idx = pending.pop()
        if idx in used: continue
        need(idx in available,'compiler library call is outside the linked module')
        used.add(idx)
        pending.extend(n.get('function') for n in available[idx].iter('static_call') if 'function' in n.attrib)
    functions = [f for idx,f in available.items() if idx in used]
    offset = len(unit.findall('function'))
    ids = {f.get('id'): str(offset+i) for i,f in enumerate(functions,1)}
    referenced = {n.get('id') for f in functions for n in f.iter('const')}
    values = [k for k in library.findall('constant') if k.get('id') in referenced]
    offset = len(unit.findall('constant'))
    constants = {c.get('id'): str(offset+i) for i,c in enumerate(values,1)}
    modules = len(unit.findall('module'))
    scopes = unit.find('lexical-scopes')
    start = len(scopes)
    need(not library.findall('global'), 'compiler library has an external or global variable')
    scopes.extend(library.find('lexical-scopes'))
    unit.extend(library.findall('module'))
    for k in values:
        # Internal providers call their helpers statically. A captured function
        # or anonymous structural type requires cross-unit type interning.
        need(not any(n.tag=='named-function' or '-' in n.get('type','') for n in k.iter()),
             'compiler library constant needs a linked type')
        k.set('id', constants[k.get('id')])
        unit.append(k)
    for f in functions:
        need(not len(f[0]), 'compiler library entry has free variables')
        f.set('id', ids[f.get('id')])
        # Private implementation function signatures are never observable as
        # XDM values. SXML has already checked the body and all its direct calls.
        f.set('type','function')
        overload=(f.get('name'), int(f.get('arity')))
        if f.get('uri') == uri and overload in wanted: f.set('standard',wanted[overload])
        for n in f.iter():
            need(n.tag not in ('function_definition','function_reference','global-ref','global_read') and
                 '-' not in n.get('type',''), 'compiler library body needs a cross-unit type or closure')
            if n.tag=='const': n.set('id', constants[n.get('id')])
            if 'function' in n.attrib:
                need(n.get('function') in ids,'compiler library call is outside the linked module')
                n.set('function',ids[n.get('function')])
            if int(n.get('module', 0)): n.set('module', str(modules+int(n.get('module'))))
            if 'scopeStart' in n.attrib: n.set('scopeStart',str(start+int(n.get('scopeStart'))))
        unit.append(f)
