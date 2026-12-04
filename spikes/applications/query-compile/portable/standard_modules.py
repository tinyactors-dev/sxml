"""Link closed, XML-toolkit-authored library functions into checked XQuery or XSLT."""
from pathlib import Path
from .frontend import need
from .modules import checked_query

# The executable definitions and their supporting functions live in these
# XQuery modules. Function arities come from SXML's checked module.
PROVIDERS = {
    ('fn', 'parts-of-dateTime'): 'calendar-records',
    ('fn', 'build-dateTime'): 'calendar-records',
    ('fn', 'build-uri'): 'uris',
    ('fn', 'parse-uri'): 'uris',
    ('fn', 'collation'): 'collations',
    ('fn', 'regex-groups'): 'regex',
    ('fn', 'regex-group'): 'regex',
    ('fn', 'parse-csv'): 'csv',
    ('fn', 'csv-to-xml'): 'csv',
    ('fn', 'serialize'): 'serialization',
    ('serialization-internal', 'serialize-profile'): 'serialization',
    ('serialization-internal', 'serialize-json'): 'serialization',
    ('fn', 'xml-to-json'): 'json-xml',
    ('fn', 'element-to-map-plan'): 'element-plans',
    ('fn', 'path'): 'paths',
    ('fn', 'format-integer'): 'integer-pictures',
    ('fn', 'pad-string'): 'strings',
    ('fn', 'trim-space'): 'strings',
    ('fn', 'transitive-closure'): 'graph',
    ('xquery-private', 'window'): 'windows',
    ('xquery-private', 'group-by'): 'grouping',
    ('xslt-private', 'error-code'): 'message-codes',
    ('xslt-private', 'format-place-marker'): 'stylesheet-numbers',
    ('xslt-private', 'for-each-group'): 'grouping',
    ('xslt-private', 'vacuous'): 'conditional-content',
    ('xslt-private', 'remove-deemed-empty'): 'conditional-content',
}


CALENDAR = [('calendar-parse',2),('calendar-value',6),('clock-part',2),('days',2),
            ('calendar-shift',8),('adjust-zone',4),('unix-time',1)]
DURATIONS = [('duration-parse',2),('duration-value',3),('duration-part',3),
             ('duration-scale',5),('duration-seconds',1),('seconds-nanos',1)]


def providers(n):
    namespace = n.get('namespace')
    name = n.get('builtin', n.get('name', ''))
    arity = int(n.get('arity',len(n)))
    key = (namespace,name,arity)
    if provider := PROVIDERS.get(key[:2]):
        yield provider, key
    if namespace == 'xslt-private' and name == 'analyze-segments':
        yield 'regex', ('regex-internal','segment',3)
    if namespace != 'fn':
        return
    from .resources import TEXT_READS
    if name in (*TEXT_READS,'doc','doc-available'):
        yield 'uris', ('uri-internal','text-resource-uri',2)
        if name == 'csv-doc':
            yield 'csv', ('fn','parse-csv',arity)
    elif name == 'regex':
        for local, count in [('compiled',1),('segment',3),('replacement',3),('analyze',4)]:
            yield 'regex', ('regex-internal',local,count)
    elif name in ('matching-segments','replace','analyze-string'):
        if name == 'analyze-string':
            yield 'regex', ('regex-internal','analyze',4)
        if name == 'replace':
            yield 'regex', ('regex-internal','replacement',3)
        yield 'regex', ('regex-internal','segment',3)
    elif name == 'base-uri':
        yield 'uris', ('uri-internal','node-base',2)
    elif name == 'resolve-uri':
        yield 'uris', ('uri-internal','resolve-reference',3)
    elif name == 'json-to-xml':
        yield 'json-xml', ('json-internal','json-document',2)


def dependencies(root, wanted):
    from .durations import needed as duration_needed
    from .calendar_values import needed as calendar_needed
    uses_calendar = uses_duration = arithmetic = False
    for n in root.iter():
        name = n.get('builtin', n.get('name',''))
        for provider, (namespace,local,arity) in providers(n):
            wanted.setdefault(provider,{})[local,arity] = namespace
        uses_calendar |= calendar_needed(n)
        uses_duration |= duration_needed(n) or name.startswith('timezone-from-')
        arithmetic |= n.get('op') in ('subtract','add')
    if uses_calendar:
        wanted.setdefault('calendar',{}).update(dict.fromkeys(CALENDAR,'calendar-internal'))
    if uses_duration or uses_calendar and arithmetic:
        wanted.setdefault('durations',{}).update(dict.fromkeys(DURATIONS,'duration-internal'))
    return arithmetic


def reachable(library, uri, overloads):
    available = {f.get('id'):f for f in library.findall('function')}
    pending = [idx for idx,f in available.items() if f.get('uri') == uri and (f.get('name'), int(f.get('arity'))) in overloads]
    used = set()
    while pending:
        idx = pending.pop()
        if idx in used: continue
        need(idx in available,'compiler library call is outside the linked module')
        used.add(idx)
        pending.extend(n.get('function') for n in available[idx].iter() if 'function' in n.attrib)
    return [f for idx,f in available.items() if idx in used]


def link(unit, frontend, work, request):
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
    if not wanted:
        return unit

    # Recheck the final link in one SXML type registry. Callback signatures,
    # function variance, and record identities then cross unit boundaries with
    # exactly the same type relationships as ordinary application functions.
    path, files, *options = request
    drivers = [work/('standard-'+provider+'.xq') for provider in wanted]
    bundle = checked_query(frontend, path, {**sources, **files}, *options, libraries=drivers)
    unit, *libraries, types = list(bundle)
    select(unit)
    for (provider, overloads), library in zip(wanted.items(), libraries, strict=True):
        select(library)
        attach(unit, library, 'urn:sxml:compiler:standard:'+provider, overloads)
    tables = {n.get('id'): n for n in types if n.tag != 'subtypes'}
    used = set()
    pending = [unit]
    while pending:
        root = pending.pop()
        for n in root.iter():
            t = n.get('type')
            if t in tables and t not in used:
                used.add(t)
                pending.append(tables[t])
    for t in types:
        if t.get('id') in used:
            unit.append(t)
    return unit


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
        k.set('id', constants[k.get('id')])
        unit.append(k)
    for f in functions:
        f.set('id', ids[f.get('id')])
        overload=(f.get('name'), int(f.get('arity')))
        if f.get('uri') == uri and overload in wanted: f.set('standard',wanted[overload])
        for n in f.iter():
            need(n.tag not in ('global-ref','global_read'), 'compiler library body needs a global')
            if n.tag=='const': n.set('id', constants[n.get('id')])
            if 'function' in n.attrib:
                need(n.get('function') in ids,'compiler library call is outside the linked module')
                n.set('function',ids[n.get('function')])
            if int(n.get('module', 0)): n.set('module', str(modules+int(n.get('module'))))
            if 'scopeStart' in n.attrib: n.set('scopeStart',str(start+int(n.get('scopeStart'))))
        unit.append(f)
    groups = {}
    for form in library.findall('static-form'):
        old = form.get('function')
        if old in ids:
            group = groups.setdefault(form.get('group'), ids[old])
            form.set('function',ids[old])
            form.set('group',group)
            unit.append(form)
