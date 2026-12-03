"""Build the recognized word-scanner application from its original XML pipeline."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from xml.etree import ElementTree as ET

from .lower import lower

HERE = Path(__file__).resolve().parent
SHARED = HERE.parents[1] / "boundary-compile"
BOUNDARY = HERE / "interface.xml"


def read_xml(command, cwd):
    return ET.fromstring(subprocess.check_output(command, cwd=cwd))


def normalized(doc):
    return (doc.tag, doc.attrib, (doc.text or '').strip(), (doc.tail or '').strip(),
            [normalized(c) for c in doc])


def build(app, dest, target):
    root = ET.parse(app).getroot()
    if (app.name != 'app.xml' or root.tag != 'application' or
        [c.tag for c in root] != ['interface', 'syntax', 'pipeline'] or
        set(root.attrib) - {'name'} or root[2].attrib or
        normalized(root[0]) != normalized(ET.parse(BOUNDARY).getroot()) or
        [c.tag for c in root[2]] != ['parse','project'] or
        set(root[2][0].attrib) != {'entry','module'} or set(root[2][1].attrib) != {'stylesheet'} or
        len(root[2][0]) or len(root[2][1]) or root[2][0].get('entry') != 'Q{urn:example:pack}parse' or
        any('{http://www.w3.org/XML/1998/namespace}base' in e.attrib for e in root.iter())):
        raise ValueError(f"{app}: expected the word input and options/diagnostic output contract")
    schema = app.with_name(root[0].find('output').get('schema'))
    if hashlib.sha256(schema.read_bytes()).hexdigest() != '3c4979f88370c1753abeeeb44d0e87e26674a885975437e4e95c3ab253fb9de8':
        raise ValueError(f"{schema}: unsupported output schema for the argv WIT binding")
    module = (app.parent / root[2][0].attrib['module']).resolve()
    if module.parent != app.parent:
        raise ValueError(f"{module}: module and app.xml must share a static base directory")
    frontend = HERE.parent / 'build/frontend'
    if not frontend.exists():
        raise ValueError("Build the SXML frontend with make setup first")
    def ast(path, mode):
        return read_xml([frontend, path, mode], app.parent)
    source = ast(module, '--argv-ast')
    config = read_xml([os.getenv('SXML','sxml'), 'xquery', '--context-item='+str(app), HERE/'config.xq'], HERE)
    try:
        plan = lower(source, ast(HERE/'profile.xqm', '--pattern-ast'),
                     ast(HERE/'rules.xqm', '--pattern-ast'), config)
    except ValueError as exc:
        raise ValueError(f"{module}: {exc}") from exc
    with tempfile.TemporaryDirectory() as tmp:
        stage = Path(tmp)
        ET.indent(plan)
        ET.ElementTree(plan).write(stage/'plan.xml',encoding='utf-8',xml_declaration=True)
        sxml = os.getenv('SXML','sxml')
        subprocess.run([sxml,'validate','--schema='+str(HERE/'plan.xsd'),stage/'plan.xml'],check=True)
        with (stage/'scanner.c').open('wb') as stream:
            subprocess.run([sxml,'transform',HERE/'emit-c.xsl',stage/'plan.xml'],check=True,stdout=stream)
        shutil.copy(HERE/'word.h', stage)
        shutil.copy(SHARED/'argv/interface.wit', stage)
        (stage/'package.xml').write_text('<package world="argv" interface="interface.wit">'
           '<include source="word.h"/><c source="scanner.c"/></package>')
        result = stage/'out'
        subprocess.run([SHARED/'compile',stage,'--target',target,'--out',result], check=True,
                       stdout=subprocess.DEVNULL)
        ET.indent(source)
        ET.ElementTree(source).write(result/'frontend.xml',encoding='utf-8',xml_declaration=True)
        shutil.copy(stage/'plan.xml', result)
        for name in ('scanner.c','word.h'):
            shutil.copy(stage/name, result)
        shutil.copy(SHARED/'memory.h',result)
        shutil.copytree(result, dest, dirs_exist_ok=True)
    print(dest)
