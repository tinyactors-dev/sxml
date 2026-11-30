let $missing := doc-available('appears.xml')
return (
  $missing,
  file:write-text('appears.xml', serialize(<ready/>)),
  doc-available('./appears.xml'),
  try { doc('./appears.xml') } catch * { local-name-from-QName($err:code) },
  doc('appears.xml', { 'stable': false() })/*/name(),
  file:delete('appears.xml')
)
