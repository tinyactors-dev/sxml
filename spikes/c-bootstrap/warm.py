"""Resident SXML compiler for a guarded edit to one C function body."""

from contextlib import contextmanager
from hashlib import sha256
import re
import subprocess

from bootstrap import HERE


C_PUNCTUATION = re.compile(rb''' "(?:[^"\\]|\\.)*" | '(?:[^'\\]|\\.)*' | [{};] ''', re.X)


def fragment_bounds(source, function):
    """Find a candidate definition in preprocessed C; iXML verifies it later."""
    head = re.compile(rb"^[^{};\n]*\b" + function.encode() + rb"\s*\(", re.M)
    for match in head.finditer(source):
        depth = 0
        for token in C_PUNCTUATION.finditer(source, match.end()):
            if token[0] == b"{" and depth == 0:
                opening = token.start()
                depth = 1
            elif token[0] == b"{":
                depth += 1
            elif token[0] == b"}":
                depth -= 1
                if depth == 0:
                    return match.start(), opening, token.end()
            elif token[0] == b";" and depth == 0:
                break
    raise ValueError(f"No candidate definition for {function}")


def edited_fragment(original, edited, bounds, function):
    start, opening, end = bounds
    suffix = original[end:]
    if not edited.startswith(original[:opening]) or not edited.endswith(suffix):
        raise ValueError("An edit outside the original function requires a full compile")
    fragment = edited[start:len(edited) - len(suffix)]
    # Confirm that the fixed declaration and suffix bound exactly one body.
    if fragment_bounds(fragment, function) != (0, opening - start, len(fragment)):
        raise ValueError("The replacement is not one complete function")
    return fragment


LLVM_FUNCTION = re.compile(rb"^define [^\n]*? @([-\w.$]+)\([^\n]*\) \{\n.*?^\}\n", re.M | re.S)
LLVM_SYMBOL = re.compile(rb"^(?:(declare|define) [^\n]*? )?@([-\w.$]+)[ (=]")
LLVM_REFERENCE = re.compile(rb"@([-\w.$]+)")
LLVM_INTERNAL = re.compile(rb"^define internal |^@[-\w.$]+ = internal ")


class EditableModule:
    def __init__(self, base, function):
        self.base = base
        self.name = function.encode()
        self.definition, = [match for match in LLVM_FUNCTION.finditer(base) if match[1] == self.name]
        self.symbols = {
            entry[2] for line in base.splitlines() if (entry := LLVM_SYMBOL.match(line))
        }

    def split_fragment(self, fragment):
        replacement, = LLVM_FUNCTION.finditer(fragment)
        if replacement[1] != self.name or fragment[replacement.end():].strip():
            raise ValueError("LLVM edit has an unexpected definition")
        globals_ = []
        for line in fragment[:replacement.start()].splitlines(keepends=True):
            if not line.strip():
                continue
            entry = LLVM_SYMBOL.match(line)
            if entry is None:
                raise ValueError("Unexpected LLVM edit header")
            known = entry[2] in self.symbols
            if known and entry[1] != b"declare" and b" = external " not in line:
                raise ValueError("Edited function uses an existing private symbol")
            globals_.append((line, known))
        return globals_, replacement[0]

    def replace(self, fragment):
        declarations, replacement = self.split_fragment(fragment)
        extra = (line for line, known in declarations if not known)
        return (self.base[:self.definition.start()] + b"".join(extra) +
                replacement + self.base[self.definition.end():])


class SplitModule(EditableModule):
    """Keep the original module's unedited functions in a reusable object."""

    def __init__(self, base, function, identity):
        super().__init__(base, function)
        prefix = b"__sxml_edit_" + sha256(identity + b"\0" + base).hexdigest()[:16].encode() + b"_"
        self.private_names = {
            entry[2]: prefix + entry[2]
            for line in base.splitlines()
            if LLVM_INTERNAL.match(line) and (entry := LLVM_SYMBOL.match(line))
        }
        if self.symbols.intersection(self.private_names.values()):
            raise ValueError("A generated cross-object symbol collides with an original symbol")

    def rewrite(self, ir):
        lines = []
        for line in ir.splitlines(keepends=True):
            entry = LLVM_SYMBOL.match(line)
            if entry is not None and entry[2] in self.private_names:
                if LLVM_INTERNAL.match(line):
                    line = line.replace(b" internal ", b" hidden ", 1)
                elif entry[1] == b"declare":
                    line = line.replace(b"declare ", b"declare hidden ", 1)
                elif b" = external " in line:
                    line = line.replace(b" = external ", b" = external hidden ", 1)
                else:
                    raise ValueError("An internal symbol changed linkage in the LLVM edit")
            lines.append(LLVM_REFERENCE.sub(
                lambda match: b"@" + self.private_names.get(match[1], match[1]), line))
        return b"".join(lines)

    def unchanged(self):
        heading = self.definition[0].split(b" {\n", 1)[0]
        heading = heading.removeprefix(b"define ").removeprefix(b"internal ")
        declaration = b"declare " + re.sub(rb" %[-\w.$]+", b"", heading) + b"\n"
        return self.rewrite(self.base[:self.definition.start()] + declaration +
                            self.base[self.definition.end():])

    def replace(self, fragment):
        self.split_fragment(fragment)
        return self.rewrite(fragment)


def receive(process):
    reply = process.stdout.readline()
    count = int(reply) if reply else 0
    result = process.stdout.read(count)
    if not count or len(result) != count:
        raise RuntimeError("The SXML worker failed to emit LLVM")
    return result


class EditingSession:
    def __init__(self, process, source, function, whole_object):
        self.process = process
        self.function = function
        self.original = source.read_bytes()
        self.bounds = fragment_bounds(self.original, function)
        base = receive(process)
        self.module = (EditableModule(base, function) if whole_object
                       else SplitModule(base, function, bytes(source)))

    def unchanged(self):
        return self.module.unchanged()

    def replace(self, preprocessed, fragment):
        fragment.write_bytes(edited_fragment(self.original, preprocessed.read_bytes(),
                                             self.bounds, self.function))
        self.process.stdin.write(fragment.as_uri().encode() + b"\n")
        self.process.stdin.flush()
        return self.module.replace(receive(self.process))


@contextmanager
def worker(path, source, function, whole_object):
    with subprocess.Popen([path, HERE.as_uri() + "/", source.as_uri(), function],
                          cwd=HERE, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as process:
        assert process.stdin is not None and process.stdout is not None
        try:
            yield EditingSession(process, source, function, whole_object)
        finally:
            process.stdin.close()
        if process.wait() != 0:
            raise RuntimeError("SXML worker exited unsuccessfully")
