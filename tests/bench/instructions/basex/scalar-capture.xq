declare function local:run($offset as xs:integer) as xs:integer {
  sum(for-each(1 to 100000, fn($x) { ($x + $offset) mod 1000 }))
};
local:run(137)
