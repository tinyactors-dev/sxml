"""Select and amalgamate freestanding math routines for generated C.

musl-math contains verbatim files from Zig 0.14.1's lib/libc/musl/src/math
and its COPYRIGHT. The generated source retains the upstream notices.
"""
from pathlib import Path
import re

UNARY={'exp','exp10','log','log10','sin','cos','tan','asin','acos','atan','sinh','cosh','tanh'}
SIGNATURE={**dict.fromkeys(UNARY|{'sqrt'},1),'atan2':2,'pow':2,'pi':0,'e':0}
ARITY={**dict.fromkeys(UNARY,1),'atan2':2,'pow':3}  # pow carries exact integer parity

SOURCES=Path(__file__).with_name('musl-math')
DEPENDENCIES={
    'sin':('__rem_pio2','__sin','__cos'), 'cos':('__rem_pio2','__sin','__cos'),
    'tan':('__rem_pio2','__tan'), '__rem_pio2':('__rem_pio2_large',),
    '__rem_pio2_large':('scalbn',), 'atan2':('atan',),
    'exp':('exp_data','__math_oflow','__math_uflow'),
    'log':('log_data','__math_divzero','__math_invalid'),
    'pow':('pow_data','exp_data','__math_oflow','__math_uflow','__math_invalid'),
    '__math_oflow':('__math_xflow',), '__math_uflow':('__math_xflow',),
    '__expo2':('exp',), 'sinh':('expm1','__expo2'), 'cosh':('expm1','__expo2'),
    'tanh':('expm1',),
}

# The upstream files are independent translation units. Isolate their
# colliding private coefficient and function names in the single C output.
LOCAL={
    'acos':'R pio2_hi pio2_lo pS0 pS1 pS2 pS3 pS4 pS5 qS1 qS2 qS3 qS4',
    'pow':'top12 specialcase',
    '__tan':'pio4 pio4lo',
}

def c_math(names):
    order=[]
    def visit(name):
        if name in order:return
        for dep in DEPENDENCIES.get(name,()):visit(dep)
        order.append(name)
    for name in sorted(names):visit('pow' if name=='exp10' else name)
    # Freestanding binary64 environment. The upstream data tables and
    # polynomials use the non-FMA path on both native and Wasm targets.
    config=(SOURCES.parent/'math-config.c.in').read_text()
    notice='\n'.join('// '+line for line in (SOURCES/'COPYRIGHT').read_text().splitlines())
    out=[notice,config]
    bindings={n:'fm_'+n.lstrip('_') if not n.startswith('__') else 'fm_kernel_'+n[2:]
              for n in order if not n.endswith('_data')}
    out.extend(f'#define {k} {v}' for k,v in bindings.items())
    def content(path):
        source=path.read_text()
        source=re.sub(r'^#include [^\n]*\n','',source,flags=re.M)
        return source.replace('__FP_FAST_FMA','FM_USE_FMA')
    for n in order:
        if n.endswith('_data'):
            out.append(content(SOURCES/(n+'.h')).replace('extern hidden const','static const'))
        private=LOCAL.get(n,'').split()
        out.extend(f'#define {k} fm_{n.strip("_")}_{k}' for k in private)
        source=content(SOURCES/(n+'.c'))
        if n.endswith('_data'):source=source.replace('\nconst struct','\nstatic const struct')
        else:source=re.sub(r'^(double|int) '+n+r'\(',r'static \1 '+n+'(',source,flags=re.M)
        out.append(source)
        macros=re.findall(r'^#define\s+(\w+)',source,re.M)
        out.extend('#undef '+k for k in dict.fromkeys(private+macros))
    out.extend('#undef '+k for k in bindings)
    if 'pow' in names:
        out.append('''static double fm_power(double x,double y,uint32_t parity) {
    if(!parity)return fm_pow(x,y);
    double mag=fp_bits(0,x)>>63?-x:x;
    double v=y==0.0?1.0:fm_pow(mag,y);
    return parity==2 && (fp_bits(0,x)>>63)?-v:v;
}''')
    return '\n'.join(out)
