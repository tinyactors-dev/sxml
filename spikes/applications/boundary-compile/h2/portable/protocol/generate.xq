(: All three stages share one ordinary XQuery module and the public frame layout. :)
let $wire:=resolve-uri("../../../../h2-parser/wire.xml",static-base-uri())
let $tables:=resolve-uri("tables.xml",static-base-uri())
return string-join((
  replace(unparsed-text("../stream/stream.xqm"),'"../../../../h2-parser/wire.xml"',concat('"',$wire,'"'),'q'),
  concat('declare variable $h:static:=array{for $f in doc("',$tables,'")/hpack/static/field return map{"name":array{string-to-codepoints($f/@name)},"value":array{string-to-codepoints($f/@value)},"sensitive":false()}};'),
  concat('declare variable $h:trie:=array{for $n in doc("',$tables,'")/hpack/huffman/node return map{"zero":xs:integer($n/@zero),"one":xs:integer($n/@one),"symbol":xs:integer($n/@symbol)}};'),
  unparsed-text("hpack.xqm.in"),unparsed-text("events.xqm.in")
),codepoints-to-string(10))
