"""Check the word IR before either emitter sees it, including transformed IR."""
import re
from .frontend import need

IDENT=re.compile(r'[A-Za-z][A-Za-z0-9_]*\Z')
BINARY=set('add sub mul div mod eq ne lt le gt ge index and wrap-add wrap-mul fp-parse map-store'.split())
UNARY={'read','alloc','not','fail','fp-sqrt','map-entries','map-create'}

def word(s):
    return s is not None and re.fullmatch(r'0|[1-9][0-9]{0,9}',s) and int(s)<=0xffffffff

def verify(p):
    def attrs(n,required,allowed=None):
        keys=set(n.attrib)
        need(required<=keys<= (allowed or required),'invalid IR attributes for '+n.tag)
        need(not (n.text or '').strip() and not (n.tail or '').strip(),'unexpected IR text')
    attrs(p,{'entry'});need(p.tag=='program','expected IR program')
    need(all(n.tag in ('constants','function') for n in p),'unexpected IR declaration')
    pool=p.findall('constants');need(len(pool)==1 and not len(pool[0]),'expected one word pool')
    attrs(pool[0],{'words'})
    need(all(word(s) for s in pool[0].get('words').split()),'invalid pool word')
    functions={}
    for f in p.findall('function'):
        attrs(f,{'name','params'},{'name','params','source'})
        name=f.get('name');args=f.get('params').split()
        need(IDENT.fullmatch(name) and name not in functions,'invalid or duplicate function')
        need(len(set(args))==len(args) and all(IDENT.fullmatch(a) for a in args),'invalid parameters')
        functions[name]=len(args)
    need(functions.get(p.get('entry'))==1,'entry needs one word argument')
    def expr(n,scope):
        k=n.tag
        if k=='evaluation-clock':
            attrs(n,{'word'});need(not len(n) and n.get('word') in ('present','low','high'),'invalid evaluation clock field')
            return
        if k=='fp-math':
            from .math_functions import ARITY
            attrs(n,{'name'});need(ARITY.get(n.get('name'))==len(n),'unknown math intrinsic or arity')
            for arg in n:expr(arg,scope)
            return
        if k=='fp-kernel':
            attrs(n,{'format'})
            def real(x):
                if x.tag in ('fp-input','fp-uint'):
                    attrs(x,{'format'})
                    need(len(x)==1 and x.get('format') in ('f32','f64'),'invalid floating operand')
                    expr(x[0],scope)
                    return x.get('format')
                attrs(x,set())
                need(len(x)==2 and x.tag in ('fp-add','fp-sub','fp-mul','fp-div'),'invalid floating operation')
                return 'f64' if 'f64' in (real(x[0]),real(x[1])) else 'f32'
            need(len(n)==1 and real(n[0])==n.get('format'),'invalid floating result format')
            return
        if k in ('register','literal','call'):
            key='value' if k=='literal' else 'name'
            attrs(n,{key});v=n.get(key)
            if k=='register':need(not len(n) and v in scope,'undefined IR register '+v)
            if k=='literal':need(not len(n) and word(v),'invalid literal')
            if k=='call':need(functions.get(v)==len(n),'undefined function or wrong arity '+v)
        else:
            attrs(n,set())
            need((k in UNARY and len(n)==1) or (k in BINARY and len(n)==2) or (k in ('compare-words','fp-text') and len(n)==3) or (k=='fp-calc' and len(n)==4),'invalid IR expression '+k)
        for c in n:expr(c,scope)
    def statements(ns,scope,loop):
        terminal=False
        for n in ns:
            need(not terminal,'unreachable IR statement')
            k=n.tag
            if k in ('let','set'):
                attrs(n,{'name'});name=n.get('name')
                need(len(n)==1 and IDENT.fullmatch(name),'invalid assignment')
                expr(n[0],scope)
                need((name in scope)==(k=='set'),'invalid binding '+name)
                scope.add(name)
            elif k=='protect':
                attrs(n,{'error'})
                need(n.get('error') in scope and len(n) and n[-1].tag=='handler','invalid protected expression')
                statements(n[:-1],set(scope),loop)
                attrs(n[-1],set());statements(n[-1],set(scope),loop)
            else:
                attrs(n,set())
                if k in ('return','write','copy-words'):
                    need(len(n)=={'return':1,'write':2,'copy-words':3}[k],'invalid operands')
                    for x in n:expr(x,scope)
                    terminal=k=='return'
                elif k in ('if','while'):
                    need(len(n)>=1,'condition missing');expr(n[0],scope)
                    has_else=n[-1].tag=='else'
                    need(not has_else or k=='if','else outside conditional')
                    yes=statements(n[1:-1] if has_else else n[1:],set(scope),loop or k=='while')
                    if has_else:
                        attrs(n[-1],set())
                        no=statements(n[-1],set(scope),loop)
                        terminal=yes and no
                elif k in ('break','continue'):
                    need(loop and not len(n),'invalid loop control');terminal=True
                else:raise ValueError('invalid IR statement '+k)
        return terminal
    for f in p.findall('function'):
        need(statements(f,set(f.get('params').split()),False),'function can fall through '+f.get('name'))
