"""Render structured IR to freestanding C or ECMAScript. No application dispatch."""
OPS={'and':'&&','eq':'==','ne':'!=','lt':'<','le':'<=','gt':'>','ge':'>='}
C_HEADER='''#include <stdint.h>
typedef struct { uint32_t *p, cap, error, depth; } Ctx;
static uint32_t bad(Ctx *c, uint32_t e) { if (!c->error) c->error=e; return 0; }
static uint32_t rd(Ctx *c,uint32_t a) {
    return a>=2 && a<c->p[0] ? c->p[a] : bad(c,1);
}
static void wr(Ctx *c,uint32_t a,uint32_t v) {
    if (c->error) return;
    if (a<2 || a>=c->p[0]) bad(c,1); else c->p[a]=v;
}
static uint32_t alloc(Ctx *c,uint32_t n) {
    uint32_t p=c->p[0];
    if (n>c->cap-p) return bad(c,2);
    c->p[0]=p+n; return p;
}
static uint32_t add(Ctx*c,uint32_t a,uint32_t b){return a>UINT32_MAX-b?bad(c,3):a+b;}
static uint32_t sub(Ctx*c,uint32_t a,uint32_t b){return a<b?bad(c,3):a-b;}
static uint32_t mul(Ctx*c,uint32_t a,uint32_t b){return b && a>UINT32_MAX/b?bad(c,3):a*b;}
static uint32_t divi(Ctx*c,uint32_t a,uint32_t b){return b?a/b:bad(c,3);}
static uint32_t mod(Ctx*c,uint32_t a,uint32_t b){return b?a%b:bad(c,3);}
static uint32_t idx(Ctx*c,uint32_t p,uint32_t i){
    return i && i<=rd(c,p)?rd(c,add(c,p,i)):bad(c,4);
}
'''
JS_HEADER='''function bad(c,code){c.p[1]=code;throw Object.assign(Error("portable query error "+code),{code});}
function rd(c,a){const p=c.p;return a>=2 && a<p[0]?p[a]:bad(c,1);}
function wr(c,a,v){const p=c.p;if(a<2 || a>=p[0]) bad(c,1);p[a]=v;}
function alloc(c,n){const p=c.p,a=p[0];if(n>p.length-a)bad(c,2);p[0]=a+n;return a;}
function add(c,a,b){return a>4294967295-b?bad(c,3):a+b;}
function sub(c,a,b){return a<b?bad(c,3):a-b;}
function mul(c,a,b){return a*b>4294967295?bad(c,3):a*b;}
function divi(c,a,b){return b?Math.floor(a/b):bad(c,3);}
function mod(c,a,b){return b?a%b:bad(c,3);}
function idx(c,p,i){return i && i<=rd(c,p)?rd(c,add(c,p,i)):bad(c,4);}
'''
# Bases precede the first word. Return 0, 1 or 2 in unsigned lexical order.
# Prove both extents once. On malformed spans keep the checked, early-exit
# behavior, including the first differing word before an invalid address.
C_COMPARE = """static uint32_t compare_words(Ctx *c,uint32_t a,uint32_t b,uint32_t n) {
    uint32_t limit=c->p[0];
    if (a>=1 && b>=1 && a<limit && b<limit && n<limit-a && n<limit-b) {
        const uint32_t *x=c->p+a+1, *y=c->p+b+1;
        for (uint32_t i=0;i<n;++i)
            if (x[i]!=y[i]) return x[i]<y[i]?0:2;
    } else {
        for (uint32_t i=0;i<n && !c->error;++i) {
            uint32_t x=rd(c,add(c,a,i+1));
            uint32_t y=rd(c,add(c,b,i+1));
            if (x!=y) return x<y?0:2;
        }
    }
    return 1;
}"""
JS_COMPARE = """function compare_words(c,a,b,n) {
    const p=c.p, limit=p[0];
    if (a>=1 && b>=1 && a<limit && b<limit && n<limit-a && n<limit-b) {
        for (let i=1;i<=n;++i) {
            const x=p[a+i], y=p[b+i];
            if (x!==y) return x<y?0:2;
        }
    } else {
        for (let i=1;i<=n;++i) {
            const x=rd(c,add(c,a,i)), y=rd(c,add(c,b,i));
            if (x!==y) return x<y?0:2;
        }
    }
    return 1;
}"""
# Forward word copy. Freshly allocated vectors take the contiguous fast path.
C_COPY = """static void copy_words(Ctx *c,uint32_t dst,uint32_t src,uint32_t n) {
    if (c->error) return;
    uint32_t limit=c->p[0];
    if (dst>=1 && src>=1 && dst<limit && src<limit && n<limit-dst && n<limit-src) {
        for (uint32_t i=0;i<n;++i) c->p[dst+1+i]=c->p[src+1+i];
    } else {
        for (uint32_t i=0;i<n && !c->error;++i) {
            uint32_t word=rd(c,add(c,src,i+1));
            wr(c,add(c,dst,i+1),word);
        }
    }
}"""
JS_COPY = """function copy_words(c,dst,src,n) {
    const p=c.p, limit=p[0];
    if (dst>=1 && src>=1 && dst<limit && src<limit && n<limit-dst && n<limit-src &&
        (dst<=src || dst-src>=n)) {
        p.copyWithin(dst+1,src+1,src+1+n);
    } else {
        for (let i=1;i<=n;++i) {
            const word=rd(c,add(c,src,i));
            wr(c,add(c,dst,i),word);
        }
    }
}"""
from pathlib import Path
import re


def emit(program,js,selections=None,map_config=None):
    map_operations=set()
    if map_config:
        if not js and map_config["native"]=="host":map_operations.update(('map-create','map-entries'))
        if map_config.get('internal-javascript' if js else 'internal-native')=='host-table':map_operations.add('map-store')
    if selections is None: selections={}
    lines=[]
    add=lines.append
    def ident(s):
        if not re.fullmatch('[a-zA-Z][a-zA-Z0-9_]*',s or ''): raise ValueError('invalid IR identifier')
        return 'v_'+s
    def func(f): return 'f_'+ident(f)[2:]
    def args(xs): return ', '.join(['c',*xs])
    def expression(n):
        k=n.tag
        if k=='literal':
            i=int(n.attrib['value']); assert 0<=i<=0xffffffff
            return str(i)+('' if js else 'u')
        if k=='register': return ident(n.attrib['name'])
        if k=='evaluation-clock':
            return ('c.' if js else 'c->')+'clock_'+n.attrib['word']
        if k=='fp-kernel':
            def real(x):
                if x.tag in ('fp-input','fp-uint'):
                    fmt=x.get('format');v=expression(x[0])
                    if x.tag=='fp-uint':
                        native=(f'Math.fround({v})' if fmt=='f32' else v) if js else f"({'float' if fmt=='f32' else 'double'})({v})"
                    elif fmt=='f64':native=f'fp_load(c,{v})'
                    else:native=f'fp_single_value({v})' if js else f'(FP32){{.u={v}}}.f'
                    return fmt,native
                lt,a=real(x[0]);rt,b=real(x[1])
                fmt='f64' if 'f64' in (lt,rt) else 'f32'
                site=fmt+'.'+x.tag.removeprefix('fp-')
                selections[site]=selections.get(site,0)+1
                operator={'fp-add':'+','fp-sub':'-','fp-mul':'*','fp-div':'/'}[x.tag]
                value=f'({a} {operator} {b})'
                if fmt=='f32':value=f'Math.fround({value})' if js else f'(float){value}'
                return fmt,value
            fmt,value=real(n[0])
            if fmt=='f64':return f'fp_store(c,0,{value})'
            return f'fp_single_bits({value})' if js else f'(FP32){{.f={value}}}.u'
        es=[expression(c) for c in n]
        if k in ('map-entries','map-create','map-store'):
            if k not in map_operations:
                return es[-1]
            symbol = 'app_' + k.replace('-','_')
            selections[symbol] = selections.get(symbol,0)+1
            stored=f'host_{symbol}(c,{es[-1]})'
            if k=='map-store' and n[0].tag!='literal':return f'({es[0]} ? {stored} : {es[-1]})'
            return stored if k!='map-store' or es[0]!='0' else es[-1]
        if k=='fp-math':
            name=n.get('name')
            primitive=('Math.' if js else 'fm_')+('pow' if name=='exp10' else name)
            selections[primitive]=selections.get(primitive,0)+1
            if name=='pow':
                fn='fp_power' if js else 'fm_power'
                value=f'{fn}(fp_load(c,{es[0]}), fp_load(c,{es[1]}), {es[2]})'
            elif name=='exp10':value=f'{primitive}(10,fp_load(c,{es[0]}))'
            else:value=primitive+'('+', '.join('fp_load(c,'+e+')' for e in es)+')'
            return f'fp_store(c,0,{value})'
        if k=='fp-sqrt':
            selections['native square root']=selections.get('native square root',0)+1
            fn='Math.sqrt' if js else '__builtin_sqrt'
            return f'fp_store(c,0,{fn}(fp_load(c,{es[0]})))'
        if k in ('fp-parse','fp-text','fp-calc'):
            kind=('Number / Math.fround' if js else 'native float / double')
            selections[kind]=selections.get(kind,0)+1
            return f"{k.replace('-', '_')}({args(es)})"
        if k=='compare-words':
            kind='Uint32Array span comparison' if js else 'uint32_t span comparison'
            selections[kind]=selections.get(kind,0)+1
            return f'compare_words({args(es)})'
        if k in ('div','mod') and n[1].tag=='literal':
            d=int(n[1].get('value'))
            if d and d & (d-1)==0:
                kind='unsigned right shift' if k=='div' else 'low-bit mask'
                selections[kind]=selections.get(kind,0)+1
                operator=('>>>' if js else '>>') if k=='div' else '&'
                immediate=d.bit_length()-1 if k=='div' else d-1
                suffix='' if js else 'u'
                return f'({es[0]} {operator} {immediate}{suffix})'
        if k in ('wrap-add','wrap-mul'):
            if js:
                return f'(({es[0]} + {es[1]}) >>> 0)' if k=='wrap-add' else f'(Math.imul({es[0]},{es[1]}) >>> 0)'
            operator='+' if k=='wrap-add' else '*'
            return f'((uint32_t)({es[0]} {operator} {es[1]}))'
        if k in OPS:
            x=f'({es[0]} {OPS[k]} {es[1]})'
            if js and k=='and': return '+Boolean('+x+')'
            return ('+' if js else '')+x
        if k=='not': return ('+' if js else '')+f'(!{es[0]})'
        f=func(n.get('name')) if k=='call' else {'add':'add','sub':'sub','mul':'mul','div':'divi',
           'fail':'bad','mod':'mod','read':'rd','alloc':'alloc','index':'idx'}[k]
        return f'{f}({args(es)})'
    def statements(ns,d):
        for n in ns:
            pad='    '*d
            k=n.tag
            if k=='if' or k=='while':
                e=expression(n[0])
                if not js and n[0].tag in OPS and k=='if': e=e[1:-1]
                if k=='while' and not js: e='!c->error && '+e
                add(pad+f'{k} ({e}) {{')
                statements(n[1:],d+1); add(pad+'}')
            elif k=='protect':
                error=ident(n.get('error'))
                add(pad+('try {' if js else 'if (!c->error) { {'))
                statements(n[:-1],d+1)
                if js:
                    add(pad+'} catch (caught) {')
                    add(pad+'    if (!(caught.code>=100)) throw caught;')
                    add(pad+'    '+error+'=caught.code; c.p[1]=0;')
                else:
                    add(pad+'} if (c->error>=100) {')
                    add(pad+'    '+error+'=c->error; c->error=0;')
                statements(n[-1],d+1)
                add(pad+('}' if js else '} }'))
            elif k=='else':
                add('    '*(d-1)+'} else {')
                statements(n,d)
            elif k=='let' or k=='set':
                name=ident(n.get('name'))
                prefix=('let ' if js else 'uint32_t ') if k=='let' else ''
                add(pad+prefix+name+' = '+expression(n[0])+';')
            elif k=='copy-words':
                kind='Uint32Array.copyWithin' if js else 'freestanding word copy'
                selections[kind]=selections.get(kind,0)+1
                add(pad+'copy_words('+args([expression(x) for x in n])+');')
            elif k=='write':
                add(pad+'wr('+args([expression(x) for x in n])+');')
            elif k=='return':
                add(pad+'return '+expression(n[0])+';')
            elif k in ('break','continue'): add(pad+k+';')
            else: raise ValueError('unsupported statement '+k)
    def signature(f):
        names=[ident(k) for k in f.get('params','').split()]
        if js: return 'function '+func(f.get('name'))+'('+args(names)+')'
        return 'static uint32_t '+func(f.get('name'))+'('+', '.join(['Ctx *c',*['uint32_t '+p for p in names]])+')'
    # Drop unused library functions; the transitive closure includes user helpers.
    table={f.get('name'):f for f in program.findall('function')}
    used=set()
    def mark(name):
        if name in used: return
        used.add(name)
        for c in table[name].iter('call'): mark(c.get('name'))
    mark(program.get('entry'))
    functions=[f for name,f in table.items() if name in used]
    clock=any(f.find('.//evaluation-clock') is not None for f in functions)
    if clock:selections['evaluation-clock']=1
    header=JS_HEADER if js else C_HEADER
    if clock and not js:header=header.replace('error, depth;', 'error, depth, clock_present, clock_low, clock_high;')
    add(header)
    if clock and js:
        from .evaluation_clock import JS
        add(JS)
    if map_operations:
        for operation in sorted(map_operations):
            if any(f.find('.//'+operation) is not None for f in functions):
                symbol = 'app_' + operation.replace('-','_')
                if js:
                    add('function host_app_map_store(c,v) {')
                    add('    const p=c.p,before=p[0],count=rd(c,v),r=c.storeMap(p,v);')
                    add('    if(p[1])return bad(c,p[1]);')
                    add('    if(p[0]<before || p[0]>p.length || !Number.isInteger(r) || r<2 || r>=p[0] || count>p[0]-r-1 || p[r]!==count)return bad(c,1);')
                    add('    return r;\n}')
                    continue
                add('#if defined(__wasm__)')
                add(f'__attribute__((import_module("env"),import_name("{symbol}")))')
                add('#endif')
                add(f'extern uint32_t {symbol}(uint32_t *,uint32_t,uint32_t);')
                add(f'static uint32_t host_{symbol}(Ctx *c,uint32_t v) {{')
                add('    if(c->error)return 0;')
                add('    uint32_t before=c->p[0];')
                if operation=='map-store':add('    uint32_t count=rd(c,v); if(c->error)return 0;')
                add(f'    uint32_t r={symbol}(c->p,c->cap,v);')
                add('    if(c->p[1])return bad(c,c->p[1]);')
                add('    if(c->p[0]<before || c->p[0]>c->cap)return bad(c,1);')
                if operation=='map-store':add('    if(r<2 || r>=c->p[0] || count>c->p[0]-r-1 || c->p[r]!=count)return bad(c,1);')
                add('    return r;\n}')
    if any(n.tag.startswith('fp-') for f in functions for n in f.iter()):
        helpers=Path(__file__).with_name('ieee.js.in' if js else 'ieee.c.in').read_text()
        if not any(n.tag in ('fp-parse','fp-calc','fp-text') for f in functions for n in f.iter()):
            helpers=helpers.split('// Exact decimal' if js else '/* Significant decimal')[0]
        add(helpers)
        math_names={n.get('name') for f in functions for n in f.iter('fp-math')}
        if math_names and not js:
            from .math_functions import c_math
            add(c_math(math_names))
        if js and 'pow' in math_names:
            add("""function fp_power(x,y,parity) {
    if(parity) {
        const magnitude=y===0 || Math.abs(x)===1?1:Math.pow(Math.abs(x),y);
        return parity===2 && (x<0 || Object.is(x,-0))?-magnitude:magnitude;
    }
    if(x===1 || (x===-1 && Math.abs(y)===Infinity))return 1;
    return Math.pow(x,y);
}""")
    if any(f.find('.//compare-words') is not None for f in functions):
        add(JS_COMPARE if js else C_COMPARE)
    if any(f.find('.//copy-words') is not None for f in functions):
        add(JS_COPY if js else C_COPY)
    if not js:
        for f in functions: add(signature(f)+';')
    for f in functions:
        add(signature(f)+' {')
        # A wrapper balances call depth even when nested branches return early.
        if js:
            add('    if (++c.depth>256) bad(c,5);')
            add('    try {')
            statements(f,2)
            add('    } finally { --c.depth; }')
        else:
            # call depth checked at call sites by a wrapper below.
            lines[-1]=lines[-1].replace(' f_',' body_',1)
            statements(f,1)
        add('}')
        if not js:
            add(signature(f)+' {')
            add('    if (c->error || c->depth>=256) return bad(c,5);')
            add('    ++c->depth;')
            add('    uint32_t result = body_'+ident(f.get('name'))[2:]+'('+args([ident(k) for k in f.get('params','').split()])+');')
            add('    --c->depth; return c->error ? 0u : result;\n}')
    entry=func(program.get('entry'))
    if js:
        imports_store='app_map_store' in selections
        extra=',storeMap,clock=sampleClock()' if clock else (',storeMap' if imports_store else '')
        add('export function runWords(p,input'+extra+'){')
        if imports_store:add('  if(typeof storeMap!=="function")throw TypeError("internal map storage requires maps.store");')
        add('  if(!(p instanceof Uint32Array)||p.length<2||p[0]<2||p[0]>p.length)throw Error("invalid arena");')
        fields=['p','depth:0']
        if imports_store:fields.append('storeMap')
        if clock:fields.extend(['clock_present:clock===null?0:1','clock_low:clock?.[0]??0','clock_high:clock?.[1]??0'])
        context='{'+','.join(fields)+'}'
        add(f'  p[1]=0; return {entry}({context},input);\n}}')
    else:
        if clock:
            add('static uint32_t evaluate(uint32_t *words,uint32_t capacity,uint32_t input,uint32_t present,uint32_t low,uint32_t high) {')
        else:add('uint32_t app_run(uint32_t *words, uint32_t capacity, uint32_t input) {')
        add('    if (!words || capacity<2) return 0;')
        add('    if (words[0]<2 || words[0]>capacity) {words[1]=1;return 0;}')
        add('    Ctx ctx={words,capacity,0,0'+(',present,low,high' if clock else '')+'};')
        add(f'    uint32_t result={entry}(&ctx,input); words[1]=ctx.error; return result;\n}}')
        if clock:
            add('uint32_t app_run(uint32_t *p,uint32_t capacity,uint32_t input) {return evaluate(p,capacity,input,0,0,0);}')
            add('uint32_t app_run_at(uint32_t *p,uint32_t capacity,uint32_t input,uint32_t low,uint32_t high) {return evaluate(p,capacity,input,1,low,high);}')
    pool=program.find('constants').get('words','').split()
    if js:
        add('const constants=new Uint32Array(['+','.join(pool)+']);')
        add('export function initWords(p){if(p.length<2+constants.length) throw Error("arena too small");p.set(constants,2);p[0]=2+constants.length;p[1]=0;}')
    else:
        add('uint32_t app_init(uint32_t *p,uint32_t capacity) {')
        add(f'    if (!p || capacity<{2+len(pool)}u) return 0;')
        if pool:
            add('    static const uint32_t data[]={'+','.join(pool)+'};')
            add(f'    for(uint32_t i=0;i<{len(pool)}u;++i) p[2+i]=data[i];')
        add(f'    p[1]=0; return p[0]={len(pool)+2}u;\n}}')
    return '\n'.join(lines)+'\n'
