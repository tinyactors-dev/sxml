"""Generate extended grapheme segmentation from SXML's reachable UAX #29 transitions."""
from functools import lru_cache
from pathlib import Path
import subprocess
from .ir import call, element, lit, op, read, reg
from .semantic import STR, box, builder, data, each, finish, push, require, result, single, string_kind
from .unicode_runs import lookup


@lru_cache(maxsize=1)
def tables():
    frontend = Path(__file__).resolve().parents[1]/'build/frontend'
    width, runs, transitions = subprocess.check_output([frontend, '--grapheme-data'], text=True).splitlines()
    return int(width), list(map(int, runs.split())), list(map(int, transitions.split()))


def segment(c, b, argument):
    if c.program.find("function[@name='splitGraphemes']") is None:
        width, runs, transitions = tables()
        lookup(c.helper('graphemeClass', ['cp']), c.constant_words(runs), reg('cp'))
        edges = c.constant_words(transitions)
        fn = c.helper('splitGraphemes', ['text'])
        text = reg('text')
        start = fn.bind(lit(0))
        state = fn.bind(lit(0))
        clusters = builder(fn)

        def flush(block, stop):
            cluster = block.bind(call('slice', text, start, op('sub', stop, start)))
            push(block, clusters, box(block, STR, cluster))
            block.set(start, stop)

        def consume(block, scalar, index):
            column = call('graphemeClass', scalar)
            edge = block.bind(element(edges, op('add', op('mul', state, lit(width)), column)))
            flush(block.branch(op('mod', edge, lit(2))), index)
            block.set(state, op('div', edge, lit(2)))

        each(fn, text, consume)
        flush(fn.branch(read(text)), read(text))
        result(fn, finish(fn, clusters))
    text = b.bind(c.empty_string)
    present = b.branch(read(argument))
    item = single(present, argument)
    require(present, string_kind(read(item)))
    present.set(text, data(item))
    return b.bind(call('splitGraphemes', text))
