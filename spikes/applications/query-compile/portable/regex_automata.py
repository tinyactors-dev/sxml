"""Determinize boolean XPath regex searches at build time using SXML's parsed program."""
from bisect import bisect_right
from functools import lru_cache
import json
from pathlib import Path
import subprocess
import tempfile

from .ir import call, element, lit, node, op, read, reg
from .semantic import BOOL, add1, eq, result, value

LIMIT=0x110000
CHARACTERS={'CLASS','CODEPOINT','ANY','ANY_BUT_NEWLINE'}


@lru_cache(maxsize=128)
def graph_for(pattern,flags):
    with tempfile.TemporaryDirectory() as tmp:
        file=Path(tmp)/'pattern';file.write_bytes(pattern.encode())
        options=Path(tmp)/'flags';options.write_bytes(flags.encode())
        frontend=Path(__file__).resolve().parents[1]/'build/frontend'
        graph=json.loads(subprocess.check_output([frontend,file,'--regex-data',options]))
    return graph


@lru_cache(maxsize=128)
def compiled(pattern,flags):
    graph=graph_for(pattern,flags)
    if graph is None:return None
    if 'error' in graph:return graph['error']
    return determinize(graph)


def determinize(graph):
    program=[tuple(row) for row in graph['program']]
    classes=graph['classes'];word=graph['word']
    ops={op for op,_ in program}
    if ops - (CHARACTERS | {'MATCH','REPEAT_CHARACTER','SPLIT_NEXT_FIRST','SPLIT_TARGET_FIRST',
                            'JUMP','SAVE','CHECK_PROGRESS','STRING_START','STRING_END','LINE_START',
                            'LINE_END','WORD_BOUNDARY','NOT_WORD_BOUNDARY'}):
        return None
    reads=sorted(set(ins for ins in program if ins[0] in CHARACTERS))
    points={0,10,11,13,14,LIMIT}
    for op,arg in reads:
        if op=='CLASS':points.update(classes[arg])
        if op=='CODEPOINT':points.update((arg,arg+1))
    points.update(word)
    # Assign a single alphabet symbol to disjoint ranges that the pattern
    # cannot distinguish. The terminal symbol never consumes a character.
    def matches(cp,op,arg):
        if op=='CLASS':return bisect_right(classes[arg],cp)%2==1
        if op=='CODEPOINT':return cp==arg
        return op=='ANY' or cp not in (10,13)
    starts=[];symbols=[];alphabet={}
    lines=bool(ops & {'LINE_START','LINE_END'})
    for cp in sorted(points-{LIMIT}):
        key=(frozenset(ins for ins in reads if matches(cp,*ins)),lines and cp==10,
             bisect_right(word,cp)%2==1)
        symbol=alphabet.setdefault(key,len(alphabet))
        if not symbols or symbols[-1]!=symbol:starts.append(cp);symbols.append(symbol)
    alphabet=[*alphabet,(frozenset(),False,False)]
    end=len(alphabet)-1
    at_start=bool(ops & {'STRING_START','LINE_START','LINE_END'})
    initial=(frozenset({0}),at_start,False,False)
    states={initial:1};pending=[initial];table=[]
    def transition(state,symbol):
        pcs,first,previous_lf,previous_word=state
        chars,lf,is_word=alphabet[symbol];eof=symbol==end
        conditions={'STRING_START':first,'STRING_END':eof,
                    'LINE_START':first or previous_lf and not eof,
                    'LINE_END':lf or eof and not previous_lf,
                    'WORD_BOUNDARY':previous_word!=is_word,'NOT_WORD_BOUNDARY':previous_word==is_word}
        stack=list(pcs);seen=set();after={0}
        while stack:
            pc=stack.pop()
            if pc in seen:continue
            seen.add(pc);ins=program[pc];op,arg=ins
            if op=='MATCH':return 0
            if op in CHARACTERS:
                if ins in chars:after.add(pc+1)
            elif op=='REPEAT_CHARACTER':
                stack.append(pc+2)
                if program[pc+1] in chars:after.add(pc)
            elif op.startswith('SPLIT_'):stack.extend((arg,pc+1))
            elif op=='JUMP':stack.append(arg)
            elif op in ('SAVE','CHECK_PROGRESS') or conditions[op]:stack.append(pc+1)
        if eof:return 1
        nxt=(frozenset(after),False,lf,is_word)
        if nxt not in states:
            states[nxt]=len(states)+1;pending.append(nxt)
        return states[nxt]
    for state in pending:
        # Guard the potential exponential construction at build time.
        if len(pending)*len(alphabet)>65536:return None
        table.extend(transition(state,symbol) for symbol in range(len(alphabet)))
    return starts,symbols,len(alphabet),table


def lower(c,b,pattern,flags,operand):
    machine=compiled(pattern,flags)
    if machine is None:return None
    if isinstance(machine,str):return b.bind(op('fail',c.error_number(machine)))
    starts,symbols,width,table=machine
    def search(bb,seq):
        if c.program.find("function[@name='regexSymbol']") is None:
            fn=c.helper('regexSymbol',['starts','classes','ch'])
            low=fn.bind(lit(0));high=fn.bind(read(reg('starts')))
            loop=fn.child(node('while',op('lt',add1(low),high)))
            mid=loop.bind(op('add',low,op('div',op('sub',high,low),lit(2))))
            hit=loop.branch(op('le',element(reg('starts'),mid),reg('ch')))
            hit.set(low,mid);hit.child(node('else')).set(high,mid)
            result(fn,element(reg('classes'),low))
        text=bb.bind(c.string_of(bb,seq));state=bb.bind(lit(1))
        def step(loop,pos):
            symbol=loop.bind(lit(width-1))
            char=loop.branch(op('lt',pos,read(text)))
            char.set(symbol,call('regexSymbol',c.constant_words(starts),c.constant_words(symbols),element(text,pos)))
            offset=op('add',op('mul',op('sub',state,lit(1)),lit(width)),symbol)
            loop.set(state,element(c.constant_words(table),offset))
            yes=loop.branch(eq(state,lit(0)));result(yes,value(yes,BOOL,lit(1)))
        bb.loop(add1(read(text)),step)
        return value(bb,BOOL,lit(0))
    return c.operation(b,('regex-dfa',pattern,flags),[operand],search)
