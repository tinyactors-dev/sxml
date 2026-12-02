declare function local:score($row as element(person)) as xs:integer {
    xs:integer($row/@score)
};
declare function local:report($rows as element(person)*) as xs:integer {
    sum(for $row in $rows return local:score($row))
};
local:report(/catalog/person)
