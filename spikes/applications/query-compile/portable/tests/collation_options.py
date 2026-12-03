"""Validate URI construction independently of which collations a target recognizes."""
from pathlib import Path
from tempfile import TemporaryDirectory
from coverage import BIND, compare

query = BIND + """
let $key := $s(1), $value := $s(2)
return (collation({}),
        collation({'lang':xs:language('fr'),'numeric':true(),'caseLevel':false(),'version':()}),
        collation({'custom':xs:decimal('1.2'),'extra':false(),'optional':()}),
        try {collation(map:entry($key,$value))} catch * {local-name-from-QName($err:code)},
        try {collation(map:entry(xs:untypedAtomic($key),xs:untypedAtomic($value)))}
            catch * {local-name-from-QName($err:code)},
        try {collation(map{17:$value})} catch * {local-name-from-QName($err:code)},
        try {collation({'strength':($value,$value)})} catch * {local-name-from-QName($err:code)})
"""
with TemporaryDirectory() as tmp:
    compare(Path(tmp), 'collation-options', query,
            [['strength','2'],['strength','unknown'],['caseFirst','upper'],['maxVariable','punct'],
             ['numeric','true'],['fallback','no'],['lang','de-CH'],['custom','猫']])
