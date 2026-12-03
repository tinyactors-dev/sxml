"""Link closed, XML-toolkit-authored library functions into checked XQuery or XSLT."""
from pathlib import Path
from .frontend import need
from .modules import checked_query
from .standard_types import link_types

# The executable definitions and their supporting functions live in these
# XQuery modules. Function arities come from SXML's checked module.
PROVIDERS = {
    ('fn', 'parts-of-dateTime'): 'calendar-records',
    ('fn', 'build-dateTime'): 'calendar-records',
    ('fn', 'build-uri'): 'uris',
    ('fn', 'parse-uri'): 'uris',
    ('fn', 'serialize'): 'serialization',
    ('serialization-internal', 'serialize-profile'): 'serialization',
    ('serialization-internal', 'serialize-json'): 'serialization',
    ('fn', 'xml-to-json'): 'json-xml',
    ('fn', 'path'): 'paths',
    ('fn', 'format-integer'): 'integer-pictures',
    ('fn', 'pad-string'): 'strings',
    ('fn', 'trim-space'): 'strings',
    ('fn', 'transitive-closure'): 'graph',
    ('xquery-private', 'window'): 'windows',
    ('xquery-private', 'group-by'): 'grouping',
    ('xslt-private', 'for-each-group'): 'grouping',
    ('xslt-private', 'vacuous'): 'conditional-content',
    ('xslt-private', 'remove-deemed-empty'): 'conditional-content',
}


CALENDAR = [('calendar-parse',2),('calendar-value',6),('clock-part',2),('days',2),
            ('calendar-shift',8),('adjust-zone',4),('unix-time',1)]
DURATIONS = [('duration-parse',2),('duration-value',3),('duration-part',3),
             ('duration-scale',5),('duration-seconds',1),('seconds-nanos',1)]


def dependencies(root, wanted):
    from .durations import needed as duration_needed
    from .calendar_values import needed as calendar_needed
    uses_calendar = uses_duration = arithmetic = False
    for n in root.iter():
        namespace = n.get('namespace')
        name = n.get('builtin', n.get('name', ''))
        provider = PROVIDERS.get((namespace, name))
        if provider is not None:
            arity = int(n.get('arity', len(n)))
            wanted.setdefault(provider, {})[name, arity] = namespace
        if namespace == 'fn' and name == 'resolve-uri':
            wanted.setdefault('uris', {})['resolve-reference',3] = 'uri-internal'
        if namespace == 'fn' and name == 'json-to-xml':
            wanted.setdefault('json-xml', {})['json-document',2] = 'json-internal'
        uses_calendar |= calendar_needed(n)
        uses_duration |= duration_needed(n) or name.startswith('timezone-from-')
        arithmetic |= n.get('op') in ('subtract','add')
    if uses_calendar:
        wanted.setdefault('calendar',{}).update(dict.fromkeys(CALENDAR,'calendar-internal'))
    if uses_duration or uses_calendar and arithmetic:
        wanted.setdefault('durations',{}).update(dict.fromkeys(DURATIONS,'duration-internal'))
    return arithmetic


def reachable(library, uri, overloads):
    available = {f.get('id'):f for f in library.findall('function') if f.get('uri')}
    pending = [idx for idx,f in available.items() if f.get('uri') == uri and (f.get('name'), int(f.get('arity'))) in overloads]
    used = set()
    while pending:
        idx = pending.pop()
        if idx in used: continue
        need(idx in available,'compiler library call is outside the linked module')
        used.add(idx)
        pending.extend(n.get('function') for n in available[idx].iter('static_call') if 'function' in n.attrib)
    return [f for idx,f in available.items() if idx in used]


def link(unit, frontend, work):
    from .serialization import select
    select(unit)
    wanted = {}
    arithmetic = dependencies(unit, wanted)
    sources = {}
    libraries = {}
    definitions = {}
    scanned = set()
    while True:
        before = {p: dict(entries) for p, entries in wanted.items()}
        for provider, overloads in before.items():
            uri = 'urn:sxml:compiler:standard:' + provider
            if provider not in libraries:
                file = Path(__file__).parent/'standard'/(provider+'.xqm')
                driver = work/('standard-'+provider+'.xq')
                driver.write_text(f'import module namespace std="{uri}" at "{file.as_uri()}"; ()')
                if not sources:
                    sources = {p.as_uri(): p for p in file.parent.glob('*.xqm')}
                libraries[provider] = checked_query(frontend, driver, sources)
                select(libraries[provider])
                definitions[provider] = {n.get('id'): n for n in libraries[provider]
                                         if n.get('id', '').startswith(n.tag+'-')}
            library = libraries[provider]
            roots = reachable(library, uri, overloads)
            constants = {n.get('id') for f in roots for n in f.iter('const')}
            roots.extend(n for n in library.findall('constant') if n.get('id') in constants)
            while roots:
                root = roots.pop()
                if root in scanned:
                    continue
                scanned.add(root)
                dependencies(root, wanted)
                roots.extend(definitions[provider][t] for n in root.iter()
                             if (t := n.get('type')) in definitions[provider])
        if arithmetic and 'calendar' in wanted:
            wanted.setdefault('durations',{}).update(dict.fromkeys(DURATIONS,'duration-internal'))
        if before == wanted:
            break
    for provider, overloads in wanted.items():
        attach(unit, libraries[provider], 'urn:sxml:compiler:standard:'+provider, overloads)


def attach(unit, library, uri, wanted):
    functions = reachable(library, uri, wanted)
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
        need(not any(n.tag=='named-function' for n in k.iter()), 'compiler library constant needs a closure')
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
            need(n.tag not in ('function_definition','function_reference','global-ref','global_read'),
                 'compiler library body needs a cross-unit closure or global')
            if n.tag=='const': n.set('id', constants[n.get('id')])
            if 'function' in n.attrib:
                need(n.get('function') in ids,'compiler library call is outside the linked module')
                n.set('function',ids[n.get('function')])
            if int(n.get('module', 0)): n.set('module', str(modules+int(n.get('module'))))
            if 'scopeStart' in n.attrib: n.set('scopeStart',str(start+int(n.get('scopeStart'))))
        unit.append(f)
    link_types(unit, library, [*values, *functions])
