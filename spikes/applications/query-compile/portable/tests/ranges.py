"""Exercise compact range consumers and a shared range with an escaping use."""
from pathlib import Path
import tempfile
from coverage import BIND, compare
from check import make, targets

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    recursion = """declare function local:walk($n as xs:integer, $total as xs:integer) {
        let $r := 10 to $n return if ($n le 10) then $total
        else local:walk($n - 1, $total + count($r))
    };"""
    compare(work, 'recursive-range', recursion+BIND+"string(local:walk(xs:integer($s?1), 0))", [['10'],['18']])
    query = BIND + """
    let $lo := xs:integer($s?1), $hi := xs:integer($s?2), $r := $lo to $hi
    return (count($r), head($r), foot($r), exists($r), empty($r),
      starts-with-subsequence($r, $lo), ends-with-subsequence($r, $hi),
      contains-subsequence($r, ($lo + 1) to ($hi - 1)),
      string-join($r ! string(.), ',')) ! string(.)"""
    compare(work, 'shared-ranges', query, [
        ['-4','3'], ['0','0'], ['1','-1'], ['4294967295','4294967298'], ['-4294967299','-4294967297']])

    # A materializing reference is a poor oracle for a 21-digit extent. The
    # expected count and endpoints follow directly from integer arithmetic.
    app = work/'large'
    app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><query source="q.xq"/></application>')
    (app/'q.xq').write_text('''declare variable $s external;
        let $n := xs:integer($s), $r := -5 to $n
        return (count($r), head($r), foot($r), starts-with-subsequence($r,(-5,-4)),
             ends-with-subsequence($r,($n - 1,$n)), contains-subsequence($r,2 to $n),
             contains-subsequence($r,2 to ($n+1))) ! string(.)''')
    make(app, app/'out', 'checked')
    n = 10**20
    assert targets(app/'out', [str(n)]) == [[str(n+6), '-5', str(n), 'true','true','true','false']]
