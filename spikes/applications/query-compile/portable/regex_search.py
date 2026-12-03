"""Lower the ordered paths of a checked XPath regex to scalar search code."""
from .ir import call, element, lit, node, op, read
from .regex_automata import CHARACTERS, graph_for
from .semantic import ARRAY, INT, STR, add1, both, box, builder, either, eq, finish, push, result, value

UNSET = 0xffffffff


def member(c, ch, ranges):
    # The number of interval starts at/before this scalar gives membership by parity.
    name = 'regexRangeMember'
    if c.program.find("function[@name='regexRangeMember']") is None:
        from .ir import reg
        fn = c.helper(name, ['ranges', 'ch'])
        table = reg('ranges')
        low = fn.bind(lit(0))
        high = fn.bind(read(table))
        loop = fn.child(node('while', op('lt', low, high)))
        mid = loop.bind(op('add', low, op('div', op('sub', high, low), lit(2))))
        yes = loop.branch(op('le', element(table, mid), reg('ch')))
        yes.set(low, add1(mid))
        yes.child(node('else')).set(high, mid)
        result(fn, op('mod', low, lit(2)))
    return call(name, c.constant_words(ranges), ch)


def case_variants(c, variants, a, b):
    from .ir import reg
    name = 'regexCaseVariants'
    if c.program.find("function[@name='regexCaseVariants']") is None:
        keys = c.constant_words([row[0] for row in variants])
        values = c.constant_words([int(c.constant_words(row[1:]).get('value')) for row in variants])
        fn = c.helper(name, ['a', 'b'])
        result(fn.branch(eq(reg('a'), reg('b'))), lit(1))
        low = fn.bind(lit(0))
        high = fn.bind(read(keys))
        loop = fn.child(node('while', op('lt', low, high)))
        mid = loop.bind(op('add', low, op('div', op('sub', high, low), lit(2))))
        cp = loop.bind(element(keys, mid))
        hit = loop.branch(eq(cp, reg('a')))
        choices = hit.bind(element(values, mid))
        hit.loop(read(choices), lambda bb, i: result(bb.branch(eq(element(choices, i), reg('b'))), lit(1)))
        result(hit, lit(0))
        before = loop.branch(op('lt', cp, reg('a')))
        before.set(low, add1(mid))
        before.child(node('else')).set(high, mid)
        result(fn, lit(0))
    return call(name, a, b)


def character(c, graph, instruction, ch):
    kind, arg = instruction
    if kind == 'CLASS':
        return member(c, ch, graph['classes'][arg])
    if kind == 'CODEPOINT':
        return eq(ch, lit(arg))
    if kind == 'ANY_BUT_NEWLINE':
        return both(op('ne', ch, lit(10)), op('ne', ch, lit(13)))
    assert kind == 'ANY'
    return lit(1)


def find(c, b, graph, text, start, slots, root):
    count = graph['slots']
    program = graph['program']
    length = b.bind(read(text))
    candidate = b.bind(start)
    budget = b.bind(lit(graph['steps']))
    attempt = b.child(node('while', op('le', candidate, length)))
    attempt.loop(lit(count), lambda bb, i: bb.write(slots, i, lit(UNSET)))
    pos = attempt.bind(candidate)
    pc = attempt.bind(lit(0))
    stack = attempt.bind(root)
    run = attempt.child(node('while', lit(1)))
    result(run.branch(op('not', budget)), op('fail', lit(5)))
    run.set(budget, op('sub', budget, lit(1)))

    def resume(bb, destination):
        bb.set(pc, lit(destination))
        bb.body.append(node('continue'))

    def save(bb, destination, assertion=0):
        # Reuse frames across alternatives, candidate starts and later matches.
        frame = bb.bind(read(stack, lit(1)))
        fresh = bb.branch(op('not', frame))
        fresh.set(frame, op('alloc', lit(5 + count)))
        fresh.write(stack, lit(1), frame)
        fresh.write(frame, lit(0), stack)
        fresh.write(frame, lit(1), lit(0))
        bb.write(frame, lit(2), lit(destination))
        bb.write(frame, lit(3), pos)
        bb.write(frame, lit(4), lit(assertion))
        bb.loop(lit(count), lambda body, i: body.write(frame, op('add', lit(5), i), read(slots, i)))
        bb.set(stack, frame)

    def restore(bb):
        bb.loop(lit(count), lambda block, i: block.write(slots, i, read(stack, op('add', lit(5), i))))

    for index, (kind, arg) in enumerate(program):
        step = run.branch(eq(pc, lit(index)))
        if kind == 'MATCH':
            step.write(slots, lit(0), candidate)
            step.write(slots, lit(1), pos)
            result(step, lit(1))
        elif kind in CHARACTERS or kind == 'REPEAT_CHARACTER':
            ahead = step.branch(op('lt', pos, length))
            repeated = kind == 'REPEAT_CHARACTER'
            ins = program[index + 1] if repeated else program[index]
            consumes = ahead.branch(character(c, graph, ins, element(text, pos)))
            if repeated:
                save(consumes, index + 2)
            consumes.set(pos, add1(pos))
            resume(consumes, index if repeated else index + 1)
            if repeated:
                resume(step, index + 2)
        elif kind.startswith('SPLIT_'):
            first, later = (index + 1, arg) if kind == 'SPLIT_NEXT_FIRST' else (arg, index + 1)
            save(step, later)
            resume(step, first)
        elif kind == 'JUMP':
            resume(step, arg)
        elif kind in ('POSITIVE_LOOK_START', 'NEGATIVE_LOOK_START'):
            positive = kind == 'POSITIVE_LOOK_START'
            # A failed positive assertion propagates failure. A failed negative
            # assertion resumes at the instruction following its LOOK_END.
            save(step, len(program) if positive else arg, 1 if positive else 2)
            resume(step, index + 1)
        elif kind == 'LOOK_END':
            discard = step.child(node('while', op('not', read(stack, lit(4)))))
            discard.set(stack, read(stack))
            negative = step.branch(eq(read(stack, lit(4)), lit(2)))
            restore(negative)
            negative.set(stack, read(stack))
            resume(negative, len(program))
            step.set(pos, read(stack, lit(3)))
            step.set(stack, read(stack))
            resume(step, index + 1)
        elif kind == 'STEP_BACK':
            room = step.branch(op('ge', pos, lit(arg)))
            room.set(pos, op('sub', pos, lit(arg)))
            resume(room, index + 1)
        elif kind == 'BACK_REFERENCE':
            first = step.bind(read(slots, lit(2 * arg)))
            last = step.bind(read(slots, lit(2 * arg + 1)))
            absent = either(eq(last, lit(UNSET)), op('gt', first, last))
            resume(step.branch(absent), index + 1)
            size = step.bind(op('sub', last, first))
            fits = step.branch(op('le', size, op('sub', length, pos)))
            if graph['variants']:
                equal = fits.bind(lit(1))
                def compare(block, i):
                    a = element(text, op('add', first, i))
                    other = element(text, op('add', pos, i))
                    differs = block.branch(op('not', case_variants(c, graph['variants'], a, other)))
                    differs.set(equal, lit(0))
                    differs.body.append(node('break'))
                fits.loop(size, compare)
            else:
                equal = eq(op('compare-words', op('add', text, pos), op('add', text, first), size), lit(1))
            matched = fits.branch(equal)
            matched.set(pos, op('add', pos, size))
            resume(matched, index + 1)
        elif kind.startswith('COUNTED_LOOP_'):
            descriptor = program[arg][1] if kind == 'COUNTED_LOOP_END' else arg
            minimum, maximum, unbounded, reluctant, counter, previous = graph['loops'][descriptor]
            n = read(slots, lit(counter))
            if kind == 'COUNTED_LOOP_START':
                step.write(slots, lit(counter), lit(0))
                resume(step, index + 1)
            elif kind == 'COUNTED_LOOP_BODY':
                step.write(slots, lit(previous), pos)
                resume(step, index + 1)
            elif kind == 'COUNTED_LOOP_CHOOSE':
                resume(step.branch(op('lt', n, lit(minimum))), index + 2)
                if not unbounded:
                    resume(step.branch(op('ge', n, lit(maximum))), index + 1)
                first, later = (index + 1, index + 2) if reluctant else (index + 2, index + 1)
                save(step, later)
                resume(step, first)
            else:
                advanced = step.branch(op('ne', read(slots, lit(previous)), pos))
                advanced.write(slots, lit(counter), add1(n))
                resume(advanced, arg)
                empty = step.branch(op('lt', n, lit(minimum)))
                empty.write(slots, lit(counter), lit(minimum))
                resume(empty, arg)
        elif kind == 'SAVE':
            step.write(slots, lit(arg), pos)
            resume(step, index + 1)
        else:
            if kind == 'CHECK_PROGRESS':
                condition = op('ne', read(slots, lit(arg)), pos)
            elif kind in ('STRING_START', 'STRING_END'):
                condition = eq(pos, lit(0) if kind == 'STRING_START' else length)
            else:
                is_word = kind in ('WORD_BOUNDARY', 'NOT_WORD_BOUNDARY')
                assert is_word or kind in ('LINE_START', 'LINE_END')
                def test(ch):
                    return member(c, ch, graph['word']) if is_word else eq(ch, lit(10))
                before = step.bind(lit(0))
                step.branch(pos).set(before, test(element(text, op('sub', pos, lit(1)))))
                after = step.bind(lit(0))
                step.branch(op('lt', pos, length)).set(after, test(element(text, pos)))
                if kind == 'LINE_START':
                    condition = either(op('not', pos), both(before, op('lt', pos, length)))
                elif kind == 'LINE_END':
                    condition = either(after, both(eq(pos, length), op('not', before)))
                else:
                    condition = op('ne' if kind == 'WORD_BOUNDARY' else 'eq', before, after)
            resume(step.branch(condition), index + 1)
        # A failed instruction leaves pc untouched. No later instruction body
        # runs, so control falls through to restoring the preferred alternative.
    run.branch(eq(stack, root)).body.append(node('break'))
    run.set(pc, read(stack, lit(2)))
    run.set(pos, read(stack, lit(3)))
    restore(run)
    run.set(stack, read(stack))
    attempt.set(candidate, add1(candidate))
    return lit(0)


def scan(c, b, name, pattern, flags, args, lower):
    graph = graph_for(pattern, flags)
    if graph is None:
        return None
    if 'error' in graph:
        return b.bind(op('fail', c.error_number(graph['error'])))

    def generate(bb, input_seq, *rest):
        text = bb.bind(c.string_of(bb, input_seq))
        slots = bb.bind(op('alloc', lit(graph['slots'])))
        root = bb.record([lit(0), lit(0)])
        def next_match(loop, start):
            return c.operation(loop, ('regex-find', pattern, flags), [text, start, slots, root],
                               lambda fn, *params: find(c, fn, graph, *params))
        return lower(c, bb, text, slots, next_match, graph, *rest)
    return c.operation(b, (name, 'regex-search', pattern, flags), args, generate)


def matches(b, text, slots, next_match, on_match):
    start = b.bind(lit(0))
    pos = b.bind(lit(0))
    loop = b.child(node('while', op('le', pos, read(text))))
    loop.branch(op('not', next_match(loop, pos))).body.append(node('break'))
    left = loop.bind(read(slots))
    end = loop.bind(read(slots, lit(1)))
    on_match(loop, start, left, end)
    loop.set(start, end)
    loop.set(pos, op('add', end, eq(left, end)))
    return start, pos


def tokenize(c, b, text, slots, next_match, graph):
    result(b.branch(op('not', read(text))), c.empty)
    out = builder(b)
    def emit(bb, first, last):
        part = bb.bind(call('slice', text, first, op('sub', last, first)))
        push(bb, out, box(bb, STR, part))
    start, pos = matches(b, text, slots, next_match,
                         lambda bb, first, left, end: emit(bb.branch(end), first, left))
    emit(b.branch(op('le', pos, read(text))), start, read(text))
    return finish(b, out)


def captures(c, b, slots, graph):
    ranges = []
    for i in range(1 + len(graph['names'])):
        first = b.bind(read(slots, lit(2 * i)))
        last = b.bind(read(slots, lit(2 * i + 1)))
        member = b.bind(c.empty)
        matched = b.branch(both(op('ne', last, lit(UNSET)), op('le', first, last)))
        member_value = matched.vector([box(matched, INT, add1(first)),
                                       box(matched, INT, op('sub', last, first))])
        matched.set(member, member_value)
        ranges.append(member)
    return value(b, ARRAY, b.vector(ranges))


def group_names(c, graph):
    def ptr(pointer):
        return int(pointer.get('value'))
    names = []
    for name in graph['names']:
        text = c.string(bytes.fromhex(name).decode())
        names.append(ptr(c.constant_words([ptr(c.atomic_constant(STR, ptr(text)))])))
    return c.constant_words([ptr(c.atomic_constant(ARRAY, ptr(c.constant_words(names))))])


def segments(c, b, text, slots, next_match, graph, gaps=False):
    text_seq = value(b, STR, text)
    names = group_names(c, graph)
    out = builder(b)
    def gap(block, first, last):
        present = block.branch(op('lt', first, last))
        slice_ = present.bind(call('slice', text, first, op('sub', last, first)))
        push(present, out, box(present, STR, slice_))
    def emit(bb, start, left, end):
        if gaps:
            gap(bb, start, left)
        segment = c.invoke(bb, c.standard['regex-internal', 'segment', 3],
                           [text_seq, captures(c, bb, slots, graph), names], active=lit(0))
        push(bb, out, element(segment, lit(0)))
    start, _ = matches(b, text, slots, next_match, emit)
    if gaps:
        gap(b, start, read(text))
    return finish(b, out)


def replacement(c, b, pattern, flags, args, known):
    from .ir import reg
    from .semantic import BOOL, append, single
    simple = known == () or isinstance(known, str) and ('q' in flags or not {'$', chr(92)}.intersection(known))
    def generate(c, bb, text, slots, next_match, graph, *params):
        out = builder(bb)
        if simple:
            literal = c.string(known or '')
        else:
            given, active = params
            names = group_names(c, graph)
            text_seq = value(bb, STR, text)
            action = c.invoke(bb, c.standard['regex-internal', 'replacement', 3],
                              [given, names, value(bb, BOOL, lit(int('q' in flags)))], active=active)
            callback = single(bb, action)
            c.invocations.add(1)
        def copy(bb, first, last):
            bb.loop(op('sub', last, first), lambda block, i: push(block, out, element(text, op('add', first, i))))
        def emit(block, start, left, end):
            copy(block, start, left)
            if simple:
                append(block, out, literal)
                return
            segment = c.invoke(block, c.standard['regex-internal', 'segment', 3],
                               [text_seq, captures(c, block, slots, graph), names], active=active)
            replaced = block.bind(call('invoke1', c.state, active, callback, segment))
            append(block, out, c.string_of(block, replaced))
        start, _ = matches(bb, text, slots, next_match, emit)
        copy(bb, start, read(text))
        return value(bb, STR, finish(bb, out))
    tag = ('replace', known) if simple else 'replace'
    operands = [args[0]] if simple else [args[0], args[2], reg('active')]
    return scan(c, b, tag, pattern, flags, operands, generate)


def analyze(c, b, text, slots, next_match, graph):
    rows = segments(c, b, text, slots, next_match, graph, gaps=True)
    parents = graph['parents']
    ancestry = []
    for first_parent in parents:
        ancestors = []
        parent = first_parent
        while parent:
            ancestors.append(c.integer_literal(parent))
            parent = parents[parent - 1]
        ancestry.append(c.constant_words([int(v.get('value')) for v in ancestors]))
    lookahead = [int(c.integer_literal(i).get('value'))
                 for i, is_look in enumerate(graph['lookahead'], 1) if is_look]
    return c.invoke(b, c.standard['regex-internal', 'analyze', 4],
                    [value(b, STR, text), rows, value(b, ARRAY, b.vector(ancestry)),
                     c.constant_words(lookahead)], active=lit(0))
