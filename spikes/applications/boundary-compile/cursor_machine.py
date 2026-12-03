"""Lower a closed XML cursor machine to a resumable freestanding C function."""
import ast
import re
import xml.etree.ElementTree as ET


def ident(name):
    if not re.fullmatch(r"[a-z][a-z0-9_]*", name):
        raise ValueError(f"invalid machine identifier {name!r}")
    return name


def emit(source, dest):
    plan = ET.parse(source).getroot()
    states = [ident(s.attrib["name"]) for s in plan.findall("state")]
    groups = {key: [ident(n) for n in plan.attrib[key].split()]
              for key in ("parts", "kinds", "reasons", "events")}
    registers = sorted({ident(x.attrib["name"]) for x in plan.iter("set")} |
                       {ident(x.attrib["into"]) for x in plan.iter("read")})
    lines = []
    def line(s, depth=0):
        lines.append("    " * depth + s)
    def member(name, names, prefix):
        if name not in names:
            raise ValueError(f"unknown {prefix} {name}")
        return prefix + name.upper()
    def expr(node):
        if isinstance(node, ast.Name):
            if node.id in registers:
                return "m->r_" + node.id
            for key, prefix in (("parts", "PART_"), ("kinds", "KIND_")):
                if node.id in groups[key]:
                    return member(node.id, groups[key], prefix)
        if isinstance(node, ast.Constant) and type(node.value) is int and 0 <= node.value < 2**64:
            return f"UINT64_C({node.value})"
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and not node.keywords:
            name = node.func.id
            args = [expr(a) for a in node.args]
            if name in ("pos", "size") and len(args) == 1 and args[0].startswith("PART_"):
                return f"m->parts[{args[0]}].{name}"
            if name == "rows" and not args:
                return "m->core.store.used"
            if name in ("lookup", "cell") and len(args) == 2:
                return f"cursor_{name}(&m->core.store, {', '.join(args)})"
        if isinstance(node, ast.BoolOp):
            op = {ast.And: " && ", ast.Or: " || "}[type(node.op)]
            return "(" + op.join(map(expr, node.values)) + ")"
        if isinstance(node, ast.BinOp):
            op = {ast.Add: "+", ast.Sub: "-"}[type(node.op)]
            return f"({expr(node.left)} {op} {expr(node.right)})"
        if isinstance(node, ast.Compare) and len(node.ops) == 1:
            if isinstance(node.ops[0], ast.In) and isinstance(node.comparators[0], ast.Tuple):
                return "(" + " || ".join(f"{expr(node.left)} == {expr(x)}" for x in node.comparators[0].elts) + ")"
            op = {ast.Eq: "==", ast.NotEq: "!=", ast.GtE: ">=", ast.LtE: "<="}[type(node.ops[0])]
            return f"({expr(node.left)} {op} {expr(node.comparators[0])})"
        raise ValueError("unsupported machine expression " + ast.dump(node))

    for names, prefix in [(states, "PC_")] + [(groups[key], prefix) for key, prefix in
             (("parts","PART_"), ("kinds","KIND_"), ("reasons","WHY_"), ("events","EVENT_"))]:
        if not names or len(names) != len(set(names)):
            raise ValueError("empty or duplicate identifiers in " + prefix)
        line("enum { " + ", ".join(prefix + n.upper() for n in names) + " };")
    line('#include "cursor.h"')
    line("typedef struct {")
    line(f"cursor_core core; cursor parts[{len(groups['parts'])}]; int pc;", 1)
    for name in registers:
        line("uint64_t r_" + name + ";", 1)
    line("} machine;")
    line("enum { MACHINE_ERROR = -1, MACHINE_DONE = -2 };")
    line("static int machine_next(machine *m) {")
    line("for (;;) {", 1)
    line("if (m->core.failed) return MACHINE_ERROR;", 2)
    line("switch (m->pc) {", 2)

    def body(nodes, depth):
        def put(s):
            line(s, depth)
        for x in nodes:
            a = x.attrib
            def e(key):
                return expr(ast.parse(a[key], mode="eval").body)
            if "part" in a:
                p = member(a["part"], groups["parts"], "PART_")
                s = f"m->parts[{p}]"
            t = x.tag
            if t == "set":
                put(f"m->r_{ident(a['name'])} = {e('to')};")
            elif t == "read":
                call = f"&m->core, &{s}, {p}"
                k = a.get("kind")
                if k in ("uleb", "sleb"):
                    rhs = f"cursor_leb({call}, {'true' if k == 'sleb' else 'false'})"
                elif k == "cstring":
                    rhs = f"cursor_string({call})"
                elif k is None:
                    rhs = f"cursor_number({call}, {e('width')})"
                else:
                    raise ValueError(k)
                put(f"m->r_{ident(a['into'])} = {rhs};")
                put("if (m->core.failed) return MACHINE_ERROR;")
            elif t in ("seek", "skip", "limit"):
                key, field, bound, op = {"seek":("to","pos",s+".limit","="),
                    "skip":("count","pos",s+".limit - "+s+".pos","+="),
                    "limit":("to","limit",s+".size","=")}[t]
                value = e(key)
                test = f"{value} > {bound}"
                if t == "limit":
                    test += f" || {value} < {s}.pos"
                at = value if t == "seek" else s+".pos"
                put(f"if ({test}) {{ cursor_fail(&m->core,{p},{at},WHY_TRUNCATED); return MACHINE_ERROR; }}")
                put(f"{s}.{field} {op} {value};")
            elif t in ("require", "fail"):
                action = f"cursor_fail(&m->core,{p},{e('at')},{member(a['why'],groups['reasons'],'WHY_')}); return MACHINE_ERROR;"
                put(f"if (!({e('test')})) {{ {action} }}" if t == "require" else action)
            elif t == "if":
                test = e("test")
                condition = test if test.startswith("(") else "(" + test + ")"
                put(f"if {condition} {{")
                body(x, depth+1)
                put("}")
            elif t == "switch":
                put(f"switch ({e('on')}) {{")
                for case in x:
                    if case.tag == "default":
                        put("default:")
                    elif case.tag == "case":
                        put("case " + str(int(case.attrib["value"], 0)) + ":")
                    else:
                        raise ValueError(case.tag)
                    body(case, depth+1)
                    line("break;", depth+1)
                put("}")
            elif t == "append":
                put("cursor_append(&m->core.store,(cursor_row){{" + ", ".join(e(k) for k in "abcd") + "}});")
            elif t == "index":
                put("cursor_index(&m->core.store," + ", ".join(e(k) for k in ("scope","key","value")) + ");")
            elif t in ("yield", "goto"):
                pc = member(a["next" if t == "yield" else "state"], states, "PC_")
                put(f"m->pc = {pc};")
                put("return " + member(a["event"], groups["events"], "EVENT_") + ";" if t == "yield" else "continue;")
            elif t == "done":
                put("return MACHINE_DONE;")
            else:
                raise ValueError("unknown machine operation " + t)
    for state in plan.findall("state"):
        line("case PC_" + state.attrib["name"].upper() + ":", 2)
        body(state, 3)
        if state[-1].tag not in ("goto", "yield", "done", "fail"):
            raise ValueError("state has no terminal transfer")
    line("default: __builtin_trap();", 2)
    line("}", 2)
    line("}", 1)
    line("}")
    dest.write_text("\n".join(lines)+"\n")
