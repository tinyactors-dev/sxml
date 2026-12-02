declare function local:read($row as element()) as xs:integer { xs:integer($row/@n) };
declare function local:adjust($n as xs:integer) as xs:integer { $n * 3 + 7 };
declare function local:score($row as element()) as xs:integer { local:adjust(local:read($row)) };
sum(/root/row ! local:score(.))
