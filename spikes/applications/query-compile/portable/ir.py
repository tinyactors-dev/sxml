"""Small structured word IR. Slots are local to a call; heap offsets are words."""
from xml.etree import ElementTree as E


def node(tag,*children,**attrs):
    result=E.Element(tag, {k:str(v) for k,v in attrs.items()})
    result.extend(children)
    return result


def lit(n): return node('literal',value=n)
def reg(name): return node('register',name=name)
def op(kind,*args): return node(kind,*args)
def call(name,*args): return node('call',*args,name=name)
def read(base, offset=None):
    return op('read',base if offset is None else op('add',base,offset))
def element(base,index):
    return read(base,op('add',lit(1),index))


class Block:
    def __init__(self,body,counter=None,integer_annotations=False,record_annotations=False):
        self.integer_annotations=integer_annotations
        self.record_annotations=record_annotations
        self.body=body
        self.counter=[0] if counter is None else counter

    def child(self,t):
        self.body.append(t)
        return Block(t,self.counter,self.integer_annotations,self.record_annotations)

    def bind(self,value):
        self.counter[0]+=1
        name='v'+str(self.counter[0])
        self.body.append(node('let',value,name=name))
        return reg(name)

    def set(self,v,value):
        self.body.append(node('set',value,name=v.get('name')))

    def write(self,base,index,value):
        self.body.append(node('write',op('add',base,index),value))

    def branch(self,condition):
        b=node('if',condition)
        self.body.append(b)
        return Block(b,self.counter,self.integer_annotations,self.record_annotations)

    def loop(self,n,body):
        i=self.bind(lit(0))
        b=self.child(node('while',op('lt',i,n)))
        body(b,i)
        b.set(i,op('add',i,lit(1)))

    def vector(self,items):
        p=self.bind(op('alloc',lit(1+len(items))))
        self.write(p,lit(0),lit(len(items)))
        for i,val in enumerate(items,1):
            self.write(p,lit(i),val)
        return p

    def record(self,items):
        p=self.bind(op('alloc',lit(len(items))))
        for i,val in enumerate(items):
            self.write(p,lit(i),val)
        return p

