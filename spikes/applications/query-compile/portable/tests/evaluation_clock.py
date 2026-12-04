"""Replay evaluation clocks over the same C, Wasm and JS ABI, including before 1970."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
from check import TEST, make, execute, SXML

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    (root/'app.xml').write_text('<application><interface entry="run"><function name="run" params="u32" result="seq:string"/><memory initial-pages="32" maximum-pages="128"/></interface><query source="clock.xq"/></application>')
    (root/'clock.xq').write_text('''declare variable $s as xs:integer external;
    try { (current-dateTime(),current-time(),current-date(),
           current-dateTime() instance of xs:dateTimeStamp,
           current-dateTime() eq dateTime(current-date(),current-time()),
           month-from-dateTime(current-dateTime()),day-from-date(current-date()),
           hours-from-time(current-time()),minutes-from-dateTime(current-dateTime()),
           empty(hours-from-dateTime(current-date())),empty(month-from-dateTime(current-time())),
           empty(dateTime((current-date())[false()],current-time())),
           map:contains(map:entry(current-dateTime(),17),dateTime(current-date(),current-time())),
           map:get(map:entry(current-date(),true()),current-date()),
           not(map:contains(map:entry(current-time(),1),current-date()))) ! string(.) }
    catch err:XPDY0002 {"missing clock"}''')
    out=root/'out'
    make(root,out,'checked')
    assert json.loads((out/'interface.json').read_text())['clock']=='unix-milliseconds'
    instants = [0, -1, 1, 10, 100, -2203977601234, 4294967296, 946684800123,
               951782400000, -62167219200000, -(1<<63), (1<<63)-1]
    for ms in instants:
        (root/'oracle.xq').write_text(f'''let $v := unix-dateTime({ms})
            return serialize(array{{($v,xs:time($v),xs:date($v),true(),true(),
                    month-from-dateTime($v),day-from-dateTime($v),hours-from-dateTime($v),
                    minutes-from-dateTime($v),true(),true(),true(),true(),true(),true()) ! string(.)}},map{{"method":"json"}})''')
        expected=json.loads(execute([SXML,'xquery','--method=text',root/'oracle.xq']))
        raw=execute(['node',TEST/'targets.mjs',out],input=b'[0]',env={**os.environ,'PARITY_TEST_UNIX_MS':str(ms)})
        assert json.loads(raw)==[expected],(ms,raw,expected)
    subprocess.run(['node',TEST/'evaluation_clock.mjs',out],check=True)
    print(f'{len(instants)} signed 64-bit instants replayed identically on C, JS and Wasm')
