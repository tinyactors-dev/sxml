"""Compile the ordered, string-set collection profile against an XML WIT contract."""
from pathlib import Path
import re
import shutil
from lxml import etree

SCALARS = {"string", "bool", "u32"}


def fail(node, message):
    raise ValueError(f"{node.base}:{node.sourceline}: {message}")


def cname(name):
    if not re.fullmatch(r"[a-z][a-z0-9]*(?:-[a-z][a-z0-9]*)*", name):
        raise ValueError(f"unsupported WIT identifier {name!r}")
    return name.replace("-", "_")


def indexed(nodes):
    result = {}
    for node in nodes:
        key = node.get("name")
        if key in result:
            fail(node, f"duplicate name {key}")
        result[key] = node
    return result


def same_names(node, actual, expected, what):
    if set(actual) != set(expected):
        fail(node, f"{what}: missing {sorted(set(expected)-set(actual))}, unexpected {sorted(set(actual)-set(expected))}")


def only(node, matches, what):
    if len(matches) != 1:
        fail(node, f"expected exactly one {what}")
    return matches[0]


class Resource:
    def __init__(self, world, contract, program):
        self.world = world
        self.program = program
        interface = only(program, [i for i in contract.findall("interface") if i.get("name") == program.get("interface")], "matching interface")
        worlds = [w for w in contract.findall("world") if w.get("name") == world]
        w = only(contract, worlds, "selected world")
        same_names(w, [x.get("name") for x in w.findall("export")], [interface.get("name")], "exported interfaces")
        if len(w.findall("import")) or any(x.tag not in ("record","resource") for x in interface):
            fail(interface, "collection profile supports an exported resource and flat records")
        self.prefix = "exports_" + "_".join(cname(n) for n in (contract.get("namespace"),contract.get("name"),interface.get("name")))
        self.records = {k:indexed(r.findall("field")) for k,r in indexed(interface.findall("record")).items()}
        for fields in self.records.values():
            for f in fields.values():
                if self.type(f) not in SCALARS:
                    fail(f, "record field must be string, bool or u32")
        self.resource = only(interface, interface.findall("resource"), "resource")
        if self.resource.get("name") != program.get("name"):
            fail(program, "resource name differs from the interface")
        self.name = cname(program.get("name"))
        self.sets = indexed(program.findall("set"))
        self.code = [f'#include "{world}.h"', '#include "storage.h"']
        self.serial = 0

    def type(self, parent):
        node = only(parent,parent.findall("type"),"type")
        name = node.get("name")
        if name == "list" and len(node) == 1:
            inner = self.type(node)
            if inner == "string" or inner in self.records:
                return "list:" + inner
        elif not len(node) and (name in SCALARS or name in self.records):
            return name
        fail(node, f"unsupported collection type {name}")

    def ctype(self, t):
        if t.startswith("list:"):
            inner = t[5:]
            prefix = self.world if inner == "string" else self.prefix
            return f"{prefix}_list_{cname(inner)}_t"
        if t in SCALARS:
            return {"string":self.world+"_string_t", "bool":"bool", "u32":"uint32_t"}[t]
        return self.prefix + "_" + cname(t) + "_t"

    def put(self, level, code):
        self.code.append("    "*level + code)

    def fresh(self, stem):
        self.serial += 1
        return f"{stem}_{self.serial}"

    def value(self, node, key, env):
        names = node.attrib[key].split(".")
        if names[0] not in env:
            fail(node, f"unknown value {names[0]}")
        t, value = env[names[0]]
        for field in names[1:]:
            f = self.records.get(t,{}).get(field)
            if f is None:
                fail(node, f"{t} has no field {field}")
            t, value = self.type(f), value + "." + cname(field)
        return t,value

    def operations(self, parent, env, result, depth):
        for op in parent:
            if op.tag == "for":
                t, value = self.value(op, "each", env)
                var = op.get("as")
                if not t.startswith("list:") or var in env:
                    fail(op, "for requires a list and a fresh variable")
                i = self.fresh("i")
                self.put(depth, f"for (size_t {i} = 0; {i} < {value}.len; ++{i}) {{")
                self.operations(op, {**env,var:(t[5:],f"{value}.ptr[{i}]")}, result, depth+1)
                self.put(depth, "}")
            elif op.tag in ("add","if"):
                t, key = self.value(op,"key",env)
                target = op.get("set")
                if target not in self.sets or t != "string":
                    fail(op, f"{target} requires a declared string set and string key, got {t}")
                args = f"&self->set_{cname(target)}, {key}.ptr, {key}.len"
                if op.tag == "add":
                    self.put(depth,f"bc_insert({args});")
                else:
                    negate = "!" if op.get("test") == "absent" else ""
                    self.put(depth, f"if ({negate}bc_contains({args})) {{")
                    self.operations(op,env,result,depth+1)
                    self.put(depth,"}")
            elif op.tag == "emit":
                if result not in self.records:
                    fail(op, "emit requires a method returning a list of records")
                fields = indexed(op.findall("field"))
                same_names(op,fields,self.records[result], "emitted fields")
                self.put(depth, "if (out->len == capacity) out->ptr = bc_grow(out->ptr,&capacity,sizeof(*out->ptr));")
                for name, f in fields.items():
                    expected = self.type(self.records[result][name])
                    if "literal" in f.attrib:
                        data = f.get("literal").encode("utf-8")
                        literal = "".join(f"\\x{b:02x}" for b in data)
                        value = f'({self.world}_string_t){{(uint8_t*)"{literal}",{len(data)}}}'
                        t = "string"
                    else:
                        t,value = self.value(f,"from",env)
                    if t != expected:
                        fail(f, f"field {name} requires {expected}, got {t}")
                    if t == "string":
                        value = f"copy_value({value})"
                    self.put(depth, f"out->ptr[out->len].{cname(name)} = {value};")
                self.put(depth,"++out->len;")
            else:
                fail(op, f"unsupported collection operation {op.tag}")

    def function(self, declaration, body, constructor):
        env, params, cleanup = {}, [], []
        base = f"{self.prefix}_{self.name}"
        if not constructor:
            params.append(f"{base}_t *self")
        for name, f in indexed(declaration.find("params").findall("field")).items():
            t = self.type(f)
            arg = self.fresh("arg")
            indirect = t not in ("u32","bool")
            params.append(f"{self.ctype(t)} {'*' if indirect else ''}{arg}")
            env[name] = t,f"(*{arg})" if indirect else arg
            if indirect:
                cleanup.append(f"RELEASE_INPUT({self.ctype(t)[:-2]}_free,{arg});")
            cleanup.append(f"(void){arg};")
        if constructor:
            result = None
            name = self.prefix + "_constructor_" + self.name
            returns = self.prefix + "_own_" + self.name + "_t"
        else:
            ret = only(declaration,declaration.findall("returns"),"method result")
            t = self.type(ret)
            if not t.startswith("list:") or t[5:] not in self.records:
                fail(ret,"expected list of records")
            result = t[5:]
            params.append(f"{self.ctype(t)} *out")
            name = self.prefix + "_method_" + self.name + "_" + cname(body.get("name"))
            returns = "void"
        self.put(0,f"{returns} {name}({', '.join(params) or 'void'}) {{")
        if constructor:
            self.put(1,f"{base}_t *self = bc_array(1,sizeof(*self));")
            for key in self.sets:
                self.put(1,f"self->set_{cname(key)} = (bc_set){{0}};")
        else:
            self.put(1,"(void)self;")
            self.put(1,"out->ptr = NULL; out->len = 0;")
            if body.find(".//emit") is not None:
                self.put(1,"size_t capacity = 0;")
        self.operations(body,env,result,1)
        for stmt in cleanup:
            self.put(1,stmt)
        if constructor:
            self.put(1,f"return {base}_new(self);")
        self.put(0,"}")

    def generate(self):
        t = self.world + "_string_t"
        self.put(0,f"static inline {t} copy_value({t} s) {{ return ({t}){{bc_bytes(s.ptr,s.len),s.len}}; }}")
        base = self.prefix + "_" + self.name
        self.put(0,f"struct {base}_t {{")
        for name in self.sets:
            self.put(1,f"bc_set set_{cname(name)};")
        self.put(0,"};")
        self.function(only(self.resource,self.resource.findall("constructor"),"constructor"),
                      self.program.find("constructor"),True)
        methods = indexed(self.resource.findall("function"))
        bodies = indexed(self.program.findall("method"))
        same_names(self.program,bodies,methods,"resource methods")
        for name,decl in methods.items():
            self.function(decl,bodies[name],False)
        self.put(0,f"void {base}_destructor({base}_t *self) {{")
        for name in self.sets:
            self.put(1,f"bc_drop_set(&self->set_{cname(name)});")
        self.put(1,"boundary_free(self);")
        self.put(0,"}")
        return "\n".join(self.code)+"\n"


def emit(stage, world, interface, source):
    parse = etree.XMLParser(remove_comments=True, resolve_entities=False, no_network=True)
    r = Resource(world,etree.parse(str(interface),parse).getroot(),etree.parse(str(source),parse).getroot())
    output = stage / "collections.c"
    output.write_text(r.generate())
    shutil.copyfile(Path(__file__).parent/"collections/storage.h",stage/"storage.h")
    return output
