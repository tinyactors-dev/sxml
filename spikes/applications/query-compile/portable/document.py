"""Lower named XPath axes over a host-supplied preorder element tape."""
from .frontend import need, quoted, same
from .ir import Block, node, reg, lit, op, call, read, element


def main(lower,main,program,signature):
    symbol,types,result=signature
    same(types,['array:Element'])
    need(list(lower.records['Element'].items())==[('parent','u32'),('last','u32'),('uri','string'),('name','string'),('attrs','array:Attribute')]
         and list(lower.records['Attribute'].items())==[('uri','string'),('name','string'),('value','string')],'invalid document tape layout')
    ns={'':''}
    variable=None
    for d in main[0]:
        if d.tag=='default_collation_declaration':
            same(quoted(d[0]),'http://www.w3.org/2005/xpath-functions/collation/codepoint')
        elif d.tag=='namespace_declaration':
            ns[d[0].text]=quoted(d[1])
        elif d.tag=='variable_declaration':
            need(variable is None and d.get('flags')=='256' and d.find('.//document_node_type') is not None
                 and d.find('.//sequence_type').get('detail')=='2','expected one external document')
            variable=d[0][0].text
        else: raise ValueError('unsupported main module declaration '+d.tag)
    need(variable is not None and len(main)==2,'expected a document query')
    lower.namespaces=ns
    fn=node('function',name=symbol,params='a0',source='main');program.append(fn)
    lower.tail(main[1],{variable:('document',reg('a0'))},Block(fn),'',result)


def axis(lower,n,env,b):
    t,base=lower.expr(n[0],env,b)
    step=n[1]
    need(step.tag=='axis_step' and len(step)==1 and step[0].tag in ('ncname','prefixed_name'),'expected a named axis')
    name=step[0].text
    prefix,local=name.split(':',1) if ':' in name else ('',name)
    need(prefix in lower.namespaces,'unknown namespace prefix')
    attr=step.get('axis')=='attribute'
    desc=n.get('op')=='double_slash' or step.get('axis')=='descendant'
    need(n.get('op') in ('slash','double_slash') and step.get('axis') in ('none','child','descendant','attribute') and not(attr and desc),'unsupported axis')
    uri=lower.constant('string',lower.namespaces[prefix] if prefix or not attr else '')
    key=lower.constant('string',local)
    tape=reg('a0'); acc=b.record([lit(0),lit(0),lit(0)])
    def named(bb,row,first,output):
        yes=bb.branch(call('string_eq',read(row,lit(first+1)),key))
        yes=yes.branch(call('string_eq',read(row,lit(first)),uri))
        yes.bind(call('push',acc,output))
    if attr:
        def attributes(bb,id):
            row=element(tape,op('sub',id,lit(1)));attrs=bb.bind(read(row,lit(4)))
            def each(child,i):
                a=child.bind(element(attrs,i));named(child,a,0,read(a,lit(2)))
            bb.loop(read(attrs),each)
        if t=='element':attributes(b,base)
        elif t=='seq:element':b.loop(read(base),lambda bb,i:attributes(bb,element(base,i)))
        else:need(t=='document','attribute axis needs nodes')
        return 'seq:attribute',b.bind(call('finish',acc))
    need(t in ('element','document','seq:element'),'element axis needs nodes')
    def item(bb,i):
        row=bb.bind(element(tape,i));id=bb.bind(op('add',i,lit(1)))
        parent=read(row,lit(0))
        def matches(origin):
            if not desc:return op('eq',parent,origin)
            end=read(element(tape,op('sub',origin,lit(1))),lit(1))
            return op('and',op('gt',id,origin),op('le',id,end))
        if t=='document':
            keep=bb if desc else bb.branch(op('eq',parent,lit(0)))
        elif t=='element':keep=bb.branch(matches(base))
        else:
            found=bb.bind(lit(0))
            def probe(child,j):
                hit=child.branch(matches(element(base,j)));hit.set(found,lit(1));hit.body.append(node('break'))
            bb.loop(read(base),probe);keep=bb.branch(found)
        named(keep,row,2,id)
    b.loop(read(tape),item)
    return 'seq:element',b.bind(call('finish',acc))
