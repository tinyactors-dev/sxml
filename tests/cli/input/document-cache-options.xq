let $external := 'dtd/article.xml',
    $invalid := 'dtd/invalid.xml',
    $include := 'xinclude/book.xml',
    $include-options := {'xinclude': true(), 'trust-external': true()}
return (
  doc-available($external, {'trust-external': true()}),
  doc-available($external, {'trust-external': false()}),
  doc-available($invalid),
  doc-available($invalid, {'dtd-validation': true()}),
  doc($include, $include-options) is doc($include, $include-options)
)
