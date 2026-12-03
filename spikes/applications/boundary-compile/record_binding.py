"""Bind a fixed-width record query to a WIT byte-list -> variant(short(u32), ready(record)) export."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET
from xpath_kernel import ident

def emit_bindings(stage, world, units):
    header = (stage/(world+".h")).read_text()
    bodies = [f'#include "{world}.h"', '#include "memory.h"']
    def struct_body(t):
        m = re.search(r'typedef struct '+re.escape(t)+r' \{(.*?)\n\} '+re.escape(t)+r';', header, re.S)
        if not m: raise ValueError(f"WIT type {t} is not a named record/variant")
        return m[1]
    used = set()
    for path, include in units:
        unit = ET.parse(path).getroot()
        kernels = {f.get("name"):f for f in unit.findall("function")}
        for bind in unit.findall("bind-record"):
            if include not in used: bodies.append(f'#include "{include}"'); used.add(include)
            export = ident(bind.attrib["export"].replace("-","_"))
            sigs = re.findall(r'void (exports_\w+_'+export+r')\('+world+r'_list_u8_t \*\w+, (\w+) \*\w+\);',header)
            if len(sigs)!=1: raise ValueError(f"expected a unique WIT byte-list -> variant export for {export}")
            symbol,t = sigs[0]
            short,ready = [ident(bind.attrib[k].replace("-","_")) for k in ("short","ready")]
            variant = struct_body(t)
            cases = re.findall(r'^\s*(\w+)\s+(\w+);',variant.split("union {",1)[1].split("}",1)[0],re.M)
            by_name = {name:typ for typ,name in cases}
            if set(by_name)!={short,ready} or by_name[short]!="uint32_t": raise ValueError("expected short(u32) and ready(record) cases")
            fields = dict((name,typ) for typ,name in re.findall(r'^\s*(\w+)\s+(\w+);',struct_body(by_name[ready]),re.M))
            mapping = {ident(f.attrib["name"]): ident(f.attrib["kernel"]) for f in bind.findall("field")}
            if set(fields)!=set(mapping) or len(mapping)!=len(bind): raise ValueError(f"incomplete record projection for {export}")
            width = int(bind.attrib["width"])
            if not 0 < width <= 0xffffffff: raise ValueError("invalid width")
            tag = t[:-2].upper() + "_"
            lines = [f"void {symbol}({world}_list_u8_t *input, {t} *out) {{",
                     f"  if (input->len < {width}u) {{",f"    out->tag = {tag}{short.upper()};",
                     f"    out->val.{short} = {width}u - input->len;", "  } else {",
                     f"    out->tag = {tag}{ready.upper()};", "    bc_span b = {input->ptr,input->len};"]
            for name,fn in mapping.items():
                k = kernels[fn]
                params = k.findall("param")
                if len(params)!=1 or params[0].get("type")!="octets" or int(params[0].get("min-count",0))>width:
                    raise ValueError(f"kernel {fn} precondition exceeds input contract")
                if k.get("returns")!="u32" or fields[name] not in ("uint8_t","uint16_t","uint32_t"):
                    raise ValueError(f"unsupported output binding for {fn}")
                lines.append(f"    uint32_t v_{name} = {fn}(b);")
                if fields[name]!="uint32_t":  # bit width in the WIT declaration is observable
                    limit = {"uint8_t":"UINT8_MAX","uint16_t":"UINT16_MAX"}[fields[name]]
                    lines.append(f"    if (v_{name} > {limit}) __builtin_trap();")
                lines.append(f"    out->val.{ready}.{name} = v_{name};")
            lines.extend(["  }",f"  RELEASE_INPUT({world}_list_u8_free,input);","}"])
            bodies.extend(lines)
    if not used: return []
    output = stage/"record-exports.c"
    output.write_text("\n".join(bodies)+"\n")
    return [output]
