declare option output:method "text";

string-join((
  '<root>',
  for $branch in 1 to 4096 return '<branch id="' || $branch || '">a<!--ignored-->é',
  for $branch in 1 to 4096 return '</branch>',
  '</root>'
), '')
