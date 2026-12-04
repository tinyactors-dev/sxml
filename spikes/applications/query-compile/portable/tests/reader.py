"""Feed the existing fixture suite to the XML-authored reader on three backends."""
from importlib.util import module_from_spec,spec_from_file_location
from pathlib import Path
import tempfile
from check import COMPILER, REF, make, targets

spec=spec_from_file_location('dwarf_fixtures', REF/'tests/dwarf/check.py')
fixtures=module_from_spec(spec)
spec.loader.exec_module(fixtures)

def word(n):
    return {'lo':n & 0xffffffff, 'hi':n>>32}

def transcript(result):
    def value(w): return w['lo'] | (w['hi']<<32)
    lines=[]
    for event in result['events']:
        tag=event['tag']
        f=list(map(value,event['fields']))
        if tag=='start_unit':
            # Projection declares address_size before offset_size.
            line=['unit',f[0],f[1],f[2],f[4],f[3]]
        elif tag=='start_entry': line=['entry',*f]
        elif tag=='attr':
            name,form,kind,v,part,length=f
            if kind==1 and v>>63: v-=1<<64
            line=['attr',name,form,kind,*([part,v,length] if kind in (6,7) else [int(bool(v)) if kind==5 else v])]
        else: line=[tag]
        lines.append(' '.join(map(str,line)))
    lines.append('error {} {} {}'.format(result['part'],value(result['offset']),result['reason']) if result['reason'] else 'done')
    return '\n'.join(lines)

def suite(work,frontend="auto"):
    batches={}
    def collect(app,fixture,expected):
        inp={'big':fixture['order']=='big', 'short':fixture['shortRead'],'parts':[
            {'base':word(fixture['stringBase'] if part=='strings' else 0),'bytes':fixture['sections'][part]}
            for part in fixtures.PARTS]}
        batches.setdefault(app,[]).append((inp,expected))
    fixtures.suite(work,collect)
    for app,batch in batches.items():
        out=COMPILER/'build'/('checked' if frontend=='checked' else 'portable')/'reader' if app==fixtures.APP else work/'extended-portable'
        make(app if app==fixtures.APP else app/'portable/reader',out,frontend)
        actual=targets(out,[x for x,_ in batch])
        for i,(r,(_,expected)) in enumerate(zip(actual,batch,strict=True)):
            assert transcript(r)==expected,(i,transcript(r),expected)
        print(f'{len(batch)} complete DWARF traces agreed on portable C, JS, Wasm and the existing cursor reader',flush=True)

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:suite(Path(tmp))
