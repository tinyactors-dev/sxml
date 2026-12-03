"""Compile XQuery modules and XSLT sequence constructors over declared ABI shapes."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import tempfile
from xml.etree import ElementTree as E
from .emit import emit
from .frontend import Lower, need, same
from .ir import Block, node, reg

HERE=Path(__file__).parent.resolve()
X='{http://www.w3.org/1999/XSL/Transform}'
XS='http://www.w3.org/2001/XMLSchema'
NAME=r'[A-Za-z_][A-Za-z0-9._-]*'


def sequence(ns):
    need(len(ns)>0,'empty stylesheet body')
    n=ns[0];tag=n.tag
    if tag==X+'variable':
        need(set(n.attrib)=={'name','select'} and re.fullmatch(NAME,n.get('name')) and not len(n),'unsupported variable')
        return 'let $'+n.get('name')+' := ('+n.get('select')+') return ('+sequence(ns[1:])+')'
    if tag==X+'sequence':
        need(set(n.attrib)=={'select'} and not len(n),'unsupported xsl:sequence')
        first=n.get('select')
    elif tag==X+'choose':
        need(not n.attrib and len(n)>=2 and n[-1].tag==X+'otherwise' and not n[-1].attrib,'expected xsl:otherwise')
        first=sequence(n[-1][:])
        for branch in reversed(n[:-1]):
            need(branch.tag==X+'when' and set(branch.attrib)=={'test'},'expected xsl:when')
            first='if ('+branch.get('test')+') then ('+sequence(branch[:])+') else ('+first+')'
    elif tag==X+'for-each':
        need(set(n.attrib)=={'select'},'unsupported for-each')
        first='('+n.get('select')+') ! ('+sequence(n[:])+')'
    else: raise ValueError('unsupported XSLT instruction '+tag)
    return '('+first+')'+(', ('+sequence(ns[1:])+')' if len(ns)>1 else '')


def translate_sheet(path,entry):
    bindings={'xsl':X[1:-1],'xs':XS,'fn':'http://www.w3.org/2005/xpath-functions',
              'array':'http://www.w3.org/2005/xpath-functions/array','map':'http://www.w3.org/2005/xpath-functions/map'}
    for _,(prefix,uri) in E.iterparse(path,events=['start-ns']):
        need(bindings.get(prefix)==uri,'unsupported stylesheet namespace binding')
    root=E.parse(path).getroot()
    need(root.tag==X+'stylesheet' and root.attrib in ({'version':'3.0'},{'version':'4.0'}),'unsupported stylesheet prolog')
    need(all(not (n.text or '').strip() and not (n.tail or '').strip() for n in root.iter()),'literal stylesheet text outside profile')
    body=None; param=None
    for n in root:
        if n.tag==X+'output' and n.attrib=={'method':'json'}: continue
        if n.tag==X+'param' and set(n.attrib)=={'name','as','required'} and n.get('required')=='yes' and not len(n):
            need(param is None and re.fullmatch(NAME,n.get('name')),'expected one input parameter')
            param=n
        elif n.tag==X+'template' and n.attrib=={'match':'/'} and body is None: body=sequence(n[:])
        else: raise ValueError('unsupported top-level stylesheet declaration')
    need(param is not None and body is not None,'expected required param and root template')
    return ('module namespace sheet="urn:portable:sheet";\ndeclare function sheet:'+entry+'($'+param.get('name')+
            ' as '+param.get('as')+') {\n'+body+'\n};\n')


MAP_IMPORTS=('app_map_entries','app_map_create','app_map_store')


def map_header(selections):
    return ''.join(f'uint32_t {name}(uint32_t *words,uint32_t capacity,uint32_t value);\n'
                   for name in MAP_IMPORTS if name in selections)


def shape(t):
    if t in ('f32','f64'): return 'xs:float' if t=='f32' else 'xs:double'
    if t=='u32': return 'xs:integer'
    if t=='bool': return 'xs:boolean'
    if t=='string': return 'xs:string'
    if t.startswith('array:'): return 'array(*)'
    if t.startswith('seq:'): return shape(t[4:])+'*'
    return 'map(*)'


def declared(n):
    if n is None:return None
    s=n.find('sequence_type')
    need(s is not None and len(s)==1,'unsupported function sequence type')
    if s[0].tag=='element_node_type' and len(s[0])==1:
        name=s[0].find('name_test_union/ncname')
        need(name is not None and s.get('detail')=='2','expected named element')
        return 'element('+name.text+')'
    need(len(s[0])==0,'unsupported nested type')
    occ=s.get('detail')
    need(occ in ('2','4'),'unsupported cardinality '+str(occ))
    return s[0].text+('*' if occ=='4' else '')


def build(app,dest,target,emit_ir=False,explain=False,passes=(),frontend_mode='auto'):
    level=os.environ.get('SXML_APP_OPT_LEVEL','2')
    need(level in ('0','1','2','3','s'),'invalid C/Wasm optimization level')
    optimize='-O'+level
    a=E.parse(app).getroot()
    need(a.tag=='application' and not a.attrib and [c.tag for c in a] in
         (['interface','query'],['interface','stylesheet']),'expected interface and one source')
    interface, specification=a
    need(set(interface.attrib)<= {'entry','input'} and 'entry' in interface.attrib,'invalid interface attributes')
    for inclusion in list(interface.findall('include')):
        need(set(inclusion.attrib)=={'source'} and not len(inclusion),'invalid interface include')
        included_file=(app.parent/inclusion.get('source')).resolve()
        imported=E.parse(included_file).getroot().find('interface')
        need(imported is not None and imported.find('include') is None,'expected a self-contained interface')
        for asset in imported.findall('resource'):
            from urllib.parse import urljoin
            need(set(asset.attrib)=={'uri','source'},'invalid included resource declaration')
            asset.set('uri',urljoin(included_file.as_uri(),asset.get('uri')))
            asset.set('source',str(included_file.parent/asset.get('source')))
        interface.remove(inclusion)
        interface.extend(imported)
    need(all(c.tag in ('record','function','static','memory','maps','resource') for c in interface),'invalid interface declaration')
    generated=specification.tag=='query' and 'generator' in specification.attrib
    source_key='generator' if generated else 'source'
    sheet_entry=None
    source_binding=specification.get('input','auto')
    if specification.tag=='stylesheet':
        need('source' in specification.attrib and set(specification.attrib)<={'source','initial-template','initial-mode','input'},
             'invalid stylesheet declaration')
        need(source_binding in ('auto','source','none'),'unknown stylesheet input binding')
        selectors=[(k,specification.get('initial-'+k)) for k in ('template','mode') if 'initial-'+k in specification.attrib]
        need(len(selectors)<=1,'a stylesheet invocation selects one template or mode')
        if selectors:sheet_entry=selectors[0]
    else:need(source_key in specification.attrib and set(specification.attrib)<={source_key,'argument'},'invalid source declaration')
    transform=specification.find('transform')
    if len(specification) and specification.tag!='stylesheet':
        need(generated and len(specification)==1 and transform is not None and
             not len(transform) and set(transform.attrib)=={'source','stylesheet'},'invalid source preparation')
    maps = interface.findall('maps')
    map_config = {'javascript': 'map', 'native': 'arena'}
    if maps:
        need(len(maps)==1 and not len(maps[0]) and set(maps[0].attrib)<=(set(map_config)|{'internal-native','internal-javascript'}),
             'invalid map representation')
        map_config.update(maps[0].attrib)
        need(map_config['javascript'] in ('map','object') and map_config['native'] in ('arena','host')
             and all(map_config.get(k,'arena') in ('arena','host-table') for k in ('internal-native','internal-javascript')),
             'unknown map representation')
    from .resources import EmbeddedResources
    assets=EmbeddedResources(app,interface)
    limits=None
    memories=interface.findall('memory')
    if memories:
        need(len(memories)==1 and set(memories[0].attrib)=={'initial-pages','maximum-pages'} and not len(memories[0]),'invalid memory limits')
        initial=int(memories[0].get('initial-pages'))
        maximum=int(memories[0].get('maximum-pages'))
        need(1<=initial<=maximum<=65535,'invalid wasm32 memory range')
        limits={'initialPages':initial,'maximumPages':maximum}
    records={}
    for r in interface.findall('record'):
        need(set(r.attrib)<= {'name','element'} and 'name' in r.attrib,'invalid record declaration')
        name=r.attrib['name']
        need(re.fullmatch(NAME,name) and name not in records and name not in ('u32','string','bool','f32','f64'),'duplicate or reserved record')
        records[name]={f.attrib['name']:f.attrib['type'] for f in r}
        need(len(records[name])==len(r) and len(r)>0 and all(f.tag=='field' and set(f.attrib)=={'name','type'} for f in r),'invalid fields')
    signatures={}
    for f in interface.findall('function'):
        need(set(f.attrib)=={'name','params','result'} and not len(f),'invalid function declaration')
        name=f.attrib['name']
        need(name not in signatures and re.fullmatch(NAME,name),'duplicate or invalid function')
        signatures[name]=('fn'+str(len(signatures)), f.get('params','').split(), f.attrib['result'])
    def valid(t):return t in ('u32','string','bool','f32','f64') or t in records or (t.startswith(('array:','seq:','map:')) and valid(t.split(':',1)[1]))
    for fs in records.values(): need(all(valid(t) for t in fs.values()),'unknown field type')
    for _,ts,tr in signatures.values(): need(all(valid(t) for t in ts+[tr]),'unknown signature type')
    boundary_types = [t for fields in records.values() for t in fields.values()]
    boundary_types.extend(t for _,params,result in signatures.values() for t in [*params,result])
    if 'host-table' in map_config.values() or any('map' in t.split(':')[:-1] for t in boundary_types):
        frontend_mode='checked'
    entry=interface.attrib['entry']
    need(entry in signatures,'missing public function')
    input_t=interface.get('input')
    if input_t is not None:
        need(input_t in records and list(records[input_t].values())==signatures[entry][1],'argument record mismatch')
    else:
        need(len(signatures[entry][1])==1,'provide a record layout for multiple entry parameters')
    frontend=HERE.parent/'build/frontend'
    need(frontend.exists(),'run make frontend in scratch/query-compile')
    source=app.parent/specification.attrib[source_key]
    sxml=os.environ.get('SXML','sxml')
    with tempfile.TemporaryDirectory() as tmp:
        stage=Path(tmp); module=source
        if generated:
            module=stage/'generated.xqm'
            args=[sxml,'xquery','--method=text']
            if transform is not None:
                context=stage/'input.xml'
                context.write_bytes(sp.check_output([sxml,'transform',app.parent/transform.get('stylesheet'),
                                                     app.parent/transform.get('source')]))
                args.append('--context-item='+str(context))
            module.write_bytes(sp.check_output([*args,source],cwd=source.parent))
        from .modules import checked_query
        request=None
        is_sheet=specification.tag=='stylesheet'
        if is_sheet:
            # The semantic frontend consumes the original sheet, including modes,
            # match patterns and ordinary XPath. Preserve the existing unboxed
            # specialization for its narrowly defined root-template ABI.
            from .modules import sheet_resources
            files=sheet_resources(source)
            settings=None
            if len(specification):
                from .stylesheet_parameters import literal_map
                settings=stage/'static-parameters.xq'
                settings.write_text(literal_map(specification))
            try:
                if frontend_mode=='checked' or settings or sheet_entry or source_binding!='auto':raise ValueError('checked stylesheet invocation')
                translated=translate_sheet(source,entry)
            except ValueError:
                request=(source,files,'sheet',sheet_entry,settings)
            else:
                sp.run([frontend,source,'--check-sheet'],check=True)
                module=stage/'sheet.xqm'; module.write_text(translated)
        lib=None
        if request is None:
            ast=E.fromstring(sp.check_output([frontend,module,'--pattern-ast']))
            lib=ast.find('library_module')
            need(lib is None or 'argument' not in specification.attrib,'a named input variable requires a main query module')
            if ast.find('main_module') is not None:
                from .modules import resources
                request=(module,resources(frontend,module,ast),'query',None)
        if request is not None:
            prefix='main'
            prolog=[]
        else:
            need(lib is not None and [c.tag for c in lib]==['module_declaration','prolog'],'expected an XQuery library module')
            prefix,ns=lib[0][0].text,lib[0][1].text[1:-1]
            probe=stage/'check.xq'
            probe.write_text(f'import module namespace check="{ns}" at "{module.as_uri()}"; ()')
            if frontend_mode!='checked':sp.run([sxml,'xquery',probe],check=True,stdout=sp.DEVNULL)
            prolog=list(lib[1])
        sigs={prefix+':'+k:v for k,v in signatures.items()}
        lower=Lower(records,sigs)
        lower.elements={r.get('name'):r.get('element') for r in interface.findall('record') if r.get('element')}
        program=node('program',entry=signatures[entry][0])
        program.extend(E.parse(HERE/'stdlib.xml').getroot())
        seen=set()
        globals_={}
        static_values={}
        static_types={el.get('name'):el.get('type') for el in interface.findall('static')}
        def has_float(t,seen):
            if t.startswith('map:'):return True
            if t.startswith(('array:','seq:')):return has_float(t.split(':',1)[1],seen)
            if t in records and t not in seen:return any(has_float(v,seen|{t}) for v in records[t].values())
            return t in ('f32','f64')
        for decl in (d for d in prolog if d.tag=='variable_declaration'):
            qname=decl[0][0].text; local=qname.split(':')[-1]
            if local not in static_types:
                if frontend_mode=='auto':return build(app,dest,target,emit_ir,explain,passes,'checked')
                continue
            # JSON folding loses signed zero and cannot carry infinities/NaN.
            # Keep float-bearing constants in the checked unit, including records.
            if 'map' in static_types[local].split(':')[:-1] or has_float(static_types[local],set()):
                if frontend_mode=='auto':return build(app,dest,target,emit_ir,explain,passes,'checked')
                if frontend_mode=='checked':continue
                raise ValueError('floating static values require checked lowering')
            need(qname.startswith(prefix+':'),'unexpected global namespace')
            query=stage/'constants.xq'
            query.write_text(f'import module namespace c="{ns}" at "{module.as_uri()}"; serialize($c:{local},map{{"method":"json"}})')
            val=json.loads(sp.check_output([sxml,'xquery','--method=text',query],cwd=module.parent))
            t=static_types[local]
            static_values[(ns,local)]=(t,val)
            if frontend_mode!='checked':globals_[qname]=(t,lower.constant(t,val))
        folded={}
        if lib is not None and frontend_mode=='checked':
            from .modules import resources
            files=resources(frontend,module,ast)
            files[module.as_uri()]=module
            wrapper=stage/'entry.xq'
            input_type=input_t or signatures[entry][1][0]
            args=(', '.join('$input?("'+field+'")' for field in records[input_t]) if input_t else '$input')
            wrapper.write_text(f'import module namespace a="{ns}" at "{module.as_uri()}";\n'
                               f'declare variable $input as {shape(input_type)} external; a:{entry}({args})')
            request=(wrapper,files,'query',None)
            folded=static_values
            prolog=[]
        checked=None
        if request is not None:
            from .semantic import Compiler
            from .standard_modules import link
            checked=link(checked_query(frontend,*request),frontend,stage,request)
            compiler=Compiler(checked,program,lower,assets)
            abi=(signatures[entry][0],[input_t],signatures[entry][2]) if input_t else signatures[entry]
            compiler.compile(abi,is_sheet,folded,source_binding,specification.get('argument'))
            seen.update(sigs)
        try:
            for f in prolog:
                if f.tag=='module_import':
                    need(f[0].text not in ('fn','array','xs','map',prefix),'unsupported imported namespace alias')
                    continue
                if f.tag=='variable_declaration': continue
                need(f.tag=='function_declaration','unsupported prolog declaration '+f.tag)
                name=f[0].text
                if name not in sigs and frontend_mode=='auto':
                    return build(app,dest,target,emit_ir,explain,passes,'checked')
                need(name in sigs and name not in seen,'undeclared function layout '+name)
                symbol,types,ret=sigs[name]; seen.add(name)
                params=f.findall('parameter_with_default')
                need(len(params)==len(types),'wrong arity '+name)
                env=dict(globals_)
                for i,(p,t) in enumerate(zip(params,types)):
                    need(len(p)==1 and declared(p[0].find('type_declaration'))==shape(t),'type mismatch for '+name+' argument '+str(i+1))
                    env[p[0][0].text]=(t,reg('a'+str(i)))
                result_type=declared(f.find('type_declaration'))
                need(result_type is None or result_type==('element('+lower.elements[ret]+')' if ret in lower.elements else shape(ret)),'result type mismatch for '+name)
                fn=node('function',name=symbol,params=' '.join('a'+str(i) for i in range(len(types))),source=name)
                program.append(fn)
                body=f.find('enclosed_expression')
                block=Block(fn)
                recursive=any(c[0].text==name for c in body.iter('function_call'))
                if recursive: block=block.child(node('while',node('literal',value='1')))
                lower.tail(body,env,block,name,ret)
                if recursive: fn.append(node('return',node('literal',value='0')))
        except ValueError as exc:
            if frontend_mode=='auto' and any(hint in str(exc) for hint in ('unsupported','outside profile')):
                return build(app,dest,target,emit_ir,explain,passes,'checked')
            raise
        program.append(node('constants',words=' '.join(map(str,lower.words))))
        need(seen==set(sigs),'interface references absent function')
        if input_t is not None and checked is None:
            wrapper=node('function',name='entry',params='input')
            from .ir import read,lit,call
            wrapper.append(node('return',call(signatures[entry][0],*[read(reg('input'),lit(i)) for i in range(len(records[input_t]))])))
            program.append(wrapper);program.set('entry','entry')
        public={'records':records,'input':input_t or signatures[entry][1][0],'output':signatures[entry][2]}
        from .membership import index_loops
        indexes=index_loops(program)
        from .verify import verify
        verify(program)
        for sheet in passes:
            ir_file=stage/'input-ir.xml'
            E.ElementTree(program).write(ir_file,encoding='utf-8')
            program=E.fromstring(sp.check_output([sxml,'transform',sheet,ir_file]))
            verify(program)
        exposed=set()
        def expose(t):
            if t.startswith(('array:','seq:','map:')):
                expose(t.split(':',1)[1])
            elif t in records and t not in exposed:
                exposed.add(t)
                for field_type in records[t].values(): expose(field_type)
        expose(public['input'])
        expose(public['output'])
        public['records']={k:v for k,v in records.items() if k in exposed}
        if checked is not None:
            public['errors']={str(code):name for name,code in compiler.errors.items()}
        if maps or any('map' in t.split(':')[:-1] for t in boundary_types):
            public['maps']=map_config
        if limits: public['memory']=limits
        c_choices,js_choices={},{}
        if target in ('native','all','wasm'):
            (stage/'app.c').write_text(emit(program,False,c_choices,map_config))
            if 'maps' in public:
                public['maps']['imports']=[name for name in MAP_IMPORTS if name in c_choices]
            from .evaluation_clock import HEADER as clock_header
            if 'evaluation-clock' in c_choices:public['clock']='unix-milliseconds'
            (stage/'app.h').write_text('#pragma once\n#include <stdint.h>\nuint32_t app_init(uint32_t *words,uint32_t capacity);\nuint32_t app_run(uint32_t *words,uint32_t capacity,uint32_t input);\n'+map_header(c_choices)+(clock_header if 'clock' in public else ''))
        if target in ('native','all'):
            sp.run([os.environ.get('CC','cc'),'-std=c17',optimize,'-ffp-contract=off','-fno-math-errno','-ffreestanding','-fno-builtin','-c','app.c','-o','app.o'],cwd=stage,check=True)
            sp.run([os.environ.get('AR','ar'),'rcs','libapp.a','app.o'],cwd=stage,check=True)
        if target in ('wasm','all'):
            memory_flags=[] if limits is None else [
                '-Wl,-z,stack-size=262144',f'-Wl,--initial-memory={initial*65536}',f'-Wl,--max-memory={maximum*65536}']
            sp.run([os.environ.get('ZIG','zig'),'cc','-target','wasm32-freestanding',optimize,'-ffp-contract=off','-fno-math-errno','-nostdlib','-fno-builtin','app.c',
                    *memory_flags,*(['-Wl,--export=app_run_at'] if 'clock' in public else []),'-Wl,--no-entry','-Wl,--export=app_run','-Wl,--export=app_init','-Wl,--export-memory','-Wl,--export=__heap_base','-Wl,--strip-all','-o','app.wasm'],cwd=stage,check=True)
        if target in ('js','all'):
            javascript=emit(program,True,js_choices,map_config)
            clock_argument=''
            if 'evaluation-clock' in js_choices:
                public['clock']='unix-milliseconds'
                clock_argument=',sampleClock(options.now)'
            if map_config.get('internal-javascript')=='host-table':
                public['maps']['javascriptImports']=['store'] if 'app_map_store' in js_choices else []
            (stage/'app.mjs').write_text(javascript+'\n'+(HERE/'host.mjs').read_text()+
                '\nexport const contract='+json.dumps(public)+';\nexport function run(input,capacity=262144,options={}){const p=new Uint32Array(capacity);initWords(p);const c=codec(contract,p);return c.get(contract.output,runWords(p,c.put(contract.input,input),options.maps?.store'+clock_argument+'));}\n')
        (stage/'interface.json').write_text(json.dumps(public,indent=2)+'\n')
        if explain:
            print('frontend: '+('SXML checked semantic IR' if checked is not None else 'unboxed typed specialization'))
            for backend,choices in [('C (also used for Wasm)',c_choices),('JS',js_choices)]:
                if choices:
                    print(backend+' reachable instruction sites: '+', '.join(f'{name}={n}' for name,n in sorted(choices.items())))
            if checked is not None:
                print('lowered semantic instructions: '+', '.join(sorted(compiler.kinds)))
            count=len(compiler.used) if checked is not None else len(seen)
            print(f'{source.name} -> {count} reachable IR functions -> {target}')
            print(f'ABI: {public["input"]} -> {public["output"]}, caller-owned word arena')
            print(f'{len(static_values)} folded globals, {len(lower.words)} constant words, '
                  f'{len(list(program.iter("while")))} loops including library bodies')
            print(f'{indexes} loop-invariant string sequence indexes')
            if checked is not None:
                print(f'  public {entry} [{program.get("entry")}]')
            else:
                for name in sorted(seen):
                    symbol,params,result=sigs[name]
                    print(f'  {name}({", ".join(params)}) -> {result} [{symbol}]')
            for sheet in passes: print(f'  IR transform {sheet}')
        if emit_ir:
            if checked is not None:
                E.indent(checked);E.ElementTree(checked).write(stage/'semantic.xml',encoding='utf-8',xml_declaration=True)
            if generated: shutil.copyfile(module,stage/'source.xqm')
            E.indent(program);E.ElementTree(program).write(stage/'lowered.xml',encoding='utf-8',xml_declaration=True)
        notice=app.parent/'NOTICE'
        if notice.is_file(): shutil.copyfile(notice,stage/'NOTICE')
        dest.mkdir(parents=True,exist_ok=True)
        for name in ('app.c','app.h','app.mjs','libapp.a','app.wasm','interface.json','lowered.xml','semantic.xml','source.xqm','NOTICE'):
            if (stage/name).exists():shutil.copyfile(stage/name,dest/name)
            elif name=='semantic.xml' and (dest/name).is_file():(dest/name).unlink()
    print(dest)
