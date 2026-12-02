declare variable $depth external := 4500;
string-join(((1 to xs:integer($depth)) ! '<n id="1">', 'x', (1 to xs:integer($depth)) ! '</n>'))
