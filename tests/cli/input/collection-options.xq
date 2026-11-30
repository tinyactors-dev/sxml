let $directory := 'options-data'
return (
  file:create-dir($directory || '/nested'),
  file:write-text($directory || '/a.xml', '<a>  <child/>  </a>'),
  file:write-text($directory || '/b.json', '{"answer":1,"answer":2}'),
  file:write-text($directory || '/c.payload', 'text payload'),
  file:write-text($directory || '/d.csv', 'name;score&#10;A;9'),
  file:write-text($directory || '/e.html', '<p>hello</p>'),
  file:write-text($directory || '/nested/note.TXT', 'nested'),
  file:write-text($directory || '/invalid.xml', '<broken>'),
  file:write-text($directory || '/fallback.json', '"\uD800"'),
  let $items := collection($directory, {
    'match': '/[a-e][.]',
    'xml-options': { 'strip-space': 'all' },
    'json-options': { 'duplicates': 'use-last' },
    'file-extensions': { 'payload': 'text/plain' },
    'csv-options': { 'separator': ';', 'header': true() }
  })
  return (
    count($items[1]/*/text()),
    $items[2]?answer,
    $items[3],
    ($items[4]?columns)[2],
    $items[5]//*:p/string()
  ),
  uri-collection($directory, {
    'form': 'directory', 'recursive': true(),
    'match': '[.]txt$', 'match-flags': 'i'
  }) ! file:name(.),
  count(collection($directory, { 'match': '[.]xml$', 'ignore-errors': true() })),
  count(collection($directory, {
    'match': '/fallback[.]json$',
    'ignore-errors': true(),
    'json-options': { 'fallback': fn($escape) { error() } }
  })),
  try { uri-collection($directory, { 'match': '[' }) }
  catch err:FORX0002 { 'bad pattern' },
  try { collection($directory, { 'file-extensions': { 'payload': true() } }) }
  catch err:XPTY0004 { 'bad media type' },
  let $stable := collection($directory, {
    'match': '/a[.]xml$', 'xml-options': { 'strip-space': 'all' }
  })
  return $stable is collection('./' || $directory, {
    'xml-options': { 'strip-space': 'all' }, 'match': '/a[.]xml$'
  }),
  let $before := count(uri-collection($directory))
  return (
    $before,
    file:write-text($directory || '/new.xml', '<new/>'),
    count(uri-collection($directory)),
    count(uri-collection($directory, { 'stable': false() }))
  ),
  file:delete($directory, true())
)
