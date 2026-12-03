"""Call closures returned from a standard module and observe new XML trees at runtime."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'csv',BIND+"""
        let $text := $s?1, $separator := $s?2, $quote := $s?3,
            $options := {'separator':$separator,'quote-character':$quote,'header':true(),
                         'comment-marker':'#','trim-whitespace':true()},
            $parse := parse-csv#2
        return (try {
            let $r := $parse($text,$options), $get := $r?get,
                $second := $parse('h,other&#10;independent,2',{'header':true()})?get,
                $doc := csv-to-xml($text,$options)
            return (type-of($r),$r instance of fn:parsed-csv-structure-record,
                    function-arity($get),$get instance of function(xs:positiveInteger,xs:string) as xs:string,
                    $get instance of function(xs:string,xs:string) as xs:string,
                    $r?columns,$r?rows ! array:size(.),$get(1,1), $second(1,'h'),
                    if (exists($r?columns[. ne ''])) then $get(1,$r?columns[. ne ''][1]) else (),
                    $get(8,8), try {$get(2,'missing')} catch * {local-name-from-QName($err:code)},
                    $doc//fn:field ! (string(@column),string(.)), $doc is csv-to-xml($text,$options),
                    empty(parse-csv(())))
        } catch * {local-name-from-QName($err:code)}) ! string(.)""",
        [[text,',','"'] for text in ('', '\n', ' a,a,\n 1,2,3\n', '#skip\rh,b\r\n"ab""cd",x',
          'h,b\n"ac\r\nde",', 'h\n"x"trailing', 'h\n"open', 'h,b\n \t\n#ignored\n\n')]
        + [['label🙂other\n🌙a🙂b🌙🙂c','🙂','🌙'], ['a,b',',',',']])
