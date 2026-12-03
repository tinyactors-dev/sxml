"""Normalize SXML slots/maps, then select an ordered string membership join."""
from dataclasses import dataclass
from xml.etree import ElementTree as ET


@dataclass(frozen=True)
class Focus:
    slot: str


@dataclass(frozen=True)
class Step:
    axis: str
    uri: str
    name: str


@dataclass(frozen=True)
class Path:
    origin: object
    steps: tuple = ()


@dataclass(frozen=True)
class StringOf:
    value: object


@dataclass(frozen=True)
class Each:
    source: object
    item: Focus
    body: object


@dataclass(frozen=True)
class Filter:
    source: object
    item: Focus
    predicate: object


@dataclass(frozen=True)
class Equal:
    left: object
    right: object


@dataclass(frozen=True)
class Not:
    condition: object


@dataclass(frozen=True)
class When:
    condition: object
    yes: object
    no: object


DOC = Path("external-document")
EMPTY = ()


def is_attr_of(value, item):
    return isinstance(value, Path) and value.origin == item and len(value.steps) == 1 and value.steps[0].axis == "attribute"


def normalize(root, file):
    def visit(node, env, location):
        def reject(reason):
            raise ValueError(f"{file}:{location[0]}:{location[1]}: unsupported specialization: {reason}")

        if node.tag == "expr":
            return visit(node[0],env,(node.get("line"),node.get("col")))
        if node.tag == "slot":
            return env[node.attrib["id"]]
        if node.tag == "global" and node.get("id") == "1":
            return DOC
        if node.tag == "let":
            value = visit(node[0],env,location)
            return visit(node[1],{**env,node.get("slot"):value},location)
        if node.tag in ("map","filter"):
            source = visit(node[0],env,location)
            item = Focus(node.attrib["slot"])
            body = visit(node[1],{**env,item.slot:item},location)
            if node.tag == "filter":
                return Filter(source,item,body)
            if isinstance(body, Path) and body.origin == item:
                if isinstance(source, Focus):
                    return Path(source,body.steps)
                if isinstance(source, Path):
                    return Path(source.origin,source.steps+body.steps)
                reject("path origin must supply nodes")
            return Each(source,item,body)
        args = [visit(child,env,location) for child in node]
        if node.tag == "step" and isinstance(args[0],Focus):
            return Path(args[0],(Step(node.attrib["axis"],node.attrib["uri"],node.attrib["name"]),))
        if node.tag == "order" and isinstance(args[0],Path):
            # The final selector pass only accepts scans with disjoint roots and
            # one uniquely named attribute per element. Those scans already have
            # document order and visit each node once.
            return args[0]
        if node.tag == "optional":
            value = args[0]
            if isinstance(value,Focus) or (isinstance(value,Path) and isinstance(value.origin,Focus)
                                           and is_attr_of(value,value.origin)):
                return value
            reject("item()? cardinality is unproven")
        if node.tag == "string":
            return StringOf(*args)
        if node.tag == "equal":
            return Equal(*args)
        if node.tag == "not":
            return Not(*args)
        if node.tag in {"true","false"}:
            return node.tag == "true"
        if node.tag == "if":
            if isinstance(args[0],(Equal,Not)) and args[1] is True and args[2] is False:
                return args[0]
            return When(*args)
        if node.tag == "empty":
            return EMPTY
        reject(node.tag)
    return visit(root[0],{},("1","1"))


def plan(root,file):
    body = normalize(root,file)

    def require(test,reason):
        if not test:
            span = root[0].attrib
            raise ValueError(f"{file}:{span['line']}:{span['col']}: unsupported specialization: {reason}")

    require(isinstance(body,Each) and isinstance(body.body,When),"expected an ordered filtered iteration")
    branch = body.body
    require(branch.no == EMPTY and isinstance(branch.yes,StringOf) and is_attr_of(branch.yes.value,body.item),
            "result must be the singleton string of one named attribute on the current element")
    cond = branch.condition
    present = not isinstance(cond,Not)
    comparison = cond if present else cond.condition
    require(isinstance(comparison,Equal),"expected a general string membership test")
    left,right = comparison.left,comparison.right
    if right == branch.yes:
        left,right = right,left
    require(left == branch.yes and isinstance(right,Each) and right.body == StringOf(right.item),
            "expected the returned key compared with an independent sequence of attribute strings")
    tree = ET.Element("membership",variable=root.get("name"),namespace=root.get("uri"),
                      keep="present" if present else "absent",collation="codepoint")
    def selector(role,path,attr=None):
        require(isinstance(path,Path) and path.origin == DOC.origin,"selector must start at the external document")
        steps = path.steps + (() if attr is None else (attr,))
        require(len(steps)==3 and steps[0].axis=="child" and steps[1].axis in {"child","descendant"}
                and steps[2].axis=="attribute","expected a document child, a child or descendant, and a named attribute")
        node = ET.SubElement(tree,role,missing="omit" if role=="index" else "empty-string")
        for label,step in zip(("root","row","key"),steps):
            ET.SubElement(node,label,axis=step.axis,uri=step.uri,name=step.name)
    selector("index",right.source)
    source = body.source
    if isinstance(source,Filter):
        # The optimizer can insert an indexed prefilter before the original
        # conditional. Elide it only if both focus and predicate agree.
        require(source.item == body.item and source.predicate == cond,"additional filter changes candidate rows")
        source = source.source
    selector("probe",source,branch.yes.value.steps[0])
    return tree
