"""Generate ordered, short-circuit comparisons for the three subsequence predicates."""
from .ir import call, element, lit, node, op, read
from .semantic import BOOL, add1, require, single, typed, value
from .traversal import callback

NAMES = {'starts-with-subsequence', 'ends-with-subsequence', 'contains-subsequence'}


def search(c, b, name, args, default):
    from .deep_equal import register
    source, pattern = args[:2]
    comparator = None
    if len(args) == 3:
        comparator = b.bind(lit(0))
        present = b.branch(read(args[2]))
        present.set(comparator, single(present, args[2]))
        require(present, op('le', call('functionArity', comparator), lit(2)))
    register(c)
    mode = c.collation(b, None, default)
    found = b.bind(lit(0))
    fits = b.branch(op('le', read(pattern), read(source)))
    last = fits.bind(op('sub', read(source), read(pattern)))
    attempts = add1(last) if name == 'contains-subsequence' else lit(1)

    def attempt(candidate, index):
        start = last if name == 'ends-with-subsequence' else index
        position = candidate.bind(lit(0))
        pair = candidate.child(node('while', op('lt', position, read(pattern))))
        left = pair.bind(element(source, op('add', start, position)))
        right = pair.bind(element(pattern, position))
        equal = pair.bind(lit(0))
        fallback = pair
        if comparator is not None:
            custom = pair.branch(comparator)
            answer = callback(c, custom, comparator, [custom.vector([left]), custom.vector([right])])
            nonempty = custom.branch(read(answer))
            nonempty.set(equal, typed(nonempty, single(nonempty, answer), BOOL))
            fallback = custom.child(node('else'))
        fallback.set(equal, call('equalItem', left, right, mode))
        pair.branch(op('not', equal)).body.append(node('break'))
        pair.set(position, add1(position))
        success = candidate.branch(op('eq', position, read(pattern)))
        success.set(found, lit(1))
        success.body.append(node('break'))

    fits.loop(attempts, attempt)
    return value(b, BOOL, found)
