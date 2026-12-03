"""Compare URI escaping, replacement and round trips with live Unicode input."""
from pathlib import Path
import random
import tempfile
from coverage import BIND, compare

query = BIND + """
let $v := $s?*, $f := decode-from-uri#1
return (encode-for-uri($v), iri-to-uri($v), escape-html-uri($v),
        $f($v), decode-from-uri(encode-for-uri($v)))"""

samples = ['', ' ![]<>^{}|`"\\#?%/@+~', 'é猫𐐷', '%41+%2B', '%EF%BF%BE%ef%bf%bf',
           '%', 'ab%f', '%xx猫', '%猫猫', '%E2%82x', '%E0%80%A0', '%ED%A0%80', '%F4%90%80%80',
           '%C0%AF', '%F0%9F%92%A9', '%00x', 'x%ff%Fe%81', 'é:/a?b=c#d']
rng = random.Random(9004)
for _ in range(30):
    samples.append(''.join(rng.choice(('é', 'x', '%', '+', f'%{rng.randrange(256):02X}')) for _ in range(12)))
with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp), 'uri-strings', query, [[], *[[s] for s in samples]])
