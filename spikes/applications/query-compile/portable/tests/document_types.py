"""Check document-node(E) across block boundaries on constructed runtime documents."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp), 'document-types', BIND+'''
        let $doc := document {
            for $token in $s?* return switch($token)
                case 'e' return <a xmlns="urn:example"><a/><a/></a>
                case 'plain' return <a/>
                case 'comment' return comment { 'c' }
                case 'pi' return processing-instruction p {'v'}
                default return text {$token}
        }
        return ($doc instance of document-node(element()),
                $doc instance of document-node(element(Q{urn:example}a)),
                $doc instance of document-node(element(a)),
                count($doc/self::document-node(element(Q{urn:example}a))),
                try {count($doc treat as document-node(element(a)))} catch * {local-name-from-QName($err:code)},
                'scalar' instance of document-node(element(a))) ! string(.)''',
        [[], ['e'], ['plain'], ['comment','e','pi'], ['e','e'], ['e',' '], ['text'], ['comment','pi']])
