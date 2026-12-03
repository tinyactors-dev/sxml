"""Checked lowering of a closed XPath scalar fragment over booleans and octet sequences."""
from dataclasses import dataclass
import re
import xml.etree.ElementTree as ET

MAX = 2**32 - 1
PRECEDENCE = {"or":1, "and":2, "eq":3, "ne":3, "lt":3, "le":3, "gt":3, "ge":3,
              "+":4, "*":5, "mod":5, "idiv":5}
C_OP = {"or":"||","and":"&&","eq":"==","ne":"!=","ge":">=","gt":">","lt":"<","le":"<=",
        "*":"*","+":"+","mod":"%","idiv":"/"}

def ident(s):
    if not re.fullmatch(r"[a-zA-Z][a-zA-Z0-9_]*",s):
        raise ValueError(f"unsupported name {s!r}")
    return s

class Parser:
    def __init__(self, src):
        self.tokens = re.findall(r"\$[a-zA-Z][a-zA-Z0-9_]*|[0-9]+|[a-zA-Z]+|[^\s]", src)
        self.pos = 0

    def peek(self):
        return self.tokens[self.pos] if self.pos < len(self.tokens) else ""

    def pop(self):
        t = self.peek()
        if not t: raise ValueError("unexpected end of XPath")
        self.pos += 1
        return t

    def expect(self, token):
        if self.pop() != token: raise ValueError(f"expected {token}")

    def expr(self, minimum=0):
        t = self.pop()
        if t == "(":
            a = self.expr()
            self.expect(")")
        elif t in ("count", "not"):
            self.expect("(")
            a = (t, self.expr())
            self.expect(")")
        elif t.startswith("$"):
            a = ("var", t[1:])
            if self.peek() == "[":
                self.pop()
                n = self.pop()
                if not n.isdecimal() or int(n) < 1: raise ValueError("expected positive literal position")
                self.expect("]")
                a = ("at", t[1:], int(n))
        elif t.isdecimal():
            a = ("lit", int(t))
        else:
            raise ValueError("unsupported XPath token " + t)
        while self.peek() in PRECEDENCE and PRECEDENCE[self.peek()] >= minimum:
            op = self.pop()
            a = (op, a, self.expr(PRECEDENCE[op] + 1))
        return a

@dataclass
class Value:
    c: str
    kind: str
    high: int = 0
    low: int = 0

def required(v, kind):
    if v.kind != kind: raise ValueError(f"expected {kind}, got {v.kind}")
    return v

def refine(expr, facts):
    if expr[0] == "and":
        refine(expr[1], facts)
        refine(expr[2], facts)
    elif expr[0] in ("ge","eq") and expr[1][0] == "count" and expr[2][0] == "lit":
        arg = expr[1][1]
        if arg[0] == "var":
            facts[arg[1]] = max(facts.get(arg[1],0), expr[2][1])

def lower(node, params, facts):
    op = node[0]
    if op == "var":
        name = node[1]
        if name not in params: raise ValueError("unbound $" + name)
        return Value(name, params[name], MAX if params[name] == "u32" else 0)
    if op == "lit":
        n = node[1]
        if n > MAX: raise ValueError("literal exceeds u32")
        return Value(str(n) + "u", "u32", n, n)
    if op == "at":
        _, name, n = node
        if params.get(name) != "octets" or facts.get(name,0) < n:
            raise ValueError(f"cannot prove ${name}[{n}] exists")
        return Value(f"((uint32_t){name}.ptr[{n-1}])", "u32", 255)
    a = lower(node[1],params,facts)
    if op == "not": return Value("(!" + required(a,"bool").c + ")", "bool")
    if op == "count": return Value(required(a,"octets").c + ".len", "u32", MAX)
    right_facts = facts.copy()
    if op == "and": refine(node[1], right_facts)
    b = lower(node[2],params,right_facts)
    kind = "bool" if op in ("and","or") else "u32"
    required(a,kind)
    required(b,kind)
    c = f"({a.c} {C_OP[op]} {b.c})"
    if op not in ("+", "*", "mod", "idiv"): return Value(c, "bool")
    if op == "+": hi = a.high + b.high
    elif op == "*": hi = a.high * b.high
    else:
        if b.low == 0: raise ValueError("cannot prove nonzero divisor")
        hi = min(a.high,b.high-1) if op == "mod" else a.high // b.low
    if hi > MAX: raise ValueError("cannot prove u32 result")
    return Value(c,"u32",hi)

def emit(src, dest):
    code = ['#include "memory.h"', '#include <stdbool.h>']
    types = {"octets":"bc_span","bool":"bool","u32":"uint32_t"}
    functions = set()
    for f in ET.parse(src).getroot().findall("function"):
        name = ident(f.attrib["name"])
        if name in functions: raise ValueError("duplicate " + name)
        functions.add(name)
        params, facts = {}, {}
        try:
            for a in f.findall("param"):
                arg = ident(a.attrib["name"])
                if arg in params: raise ValueError("duplicate parameter")
                params[arg] = a.attrib["type"]
                if "min-count" in a.attrib: facts[arg] = int(a.attrib["min-count"])
            parser = Parser(f.findtext("xpath",""))
            ast = parser.expr()
            if parser.peek(): raise ValueError("unexpected " + parser.peek())
            result = required(lower(ast,params,facts), f.attrib["returns"])
            args = ", ".join(f"{types[t]} {n}" for n,t in params.items()) or "void"
            guards = [f"if ({arg}.len > UINT32_MAX) __builtin_trap();" for arg,t in params.items() if t == "octets"]
            for arg, n in facts.items():
                if params[arg] != "octets" or not 0 <= n <= MAX: raise ValueError("invalid min-count")
                guards.append(f"if ({arg}.len < {n}u) __builtin_trap();")
            code.append(f"static inline {types[result.kind]} {name}({args}) {{ " +
                        " ".join([*guards, f"return {result.c};", "}"]))
        except (KeyError,ValueError) as e:
            raise ValueError(f"{src.name}: function {name}: {e}") from e
    dest.write_text("\n".join(code) + "\n")
