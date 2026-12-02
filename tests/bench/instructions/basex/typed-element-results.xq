declare function local:row($number as xs:integer) as element() {
  if ($number mod 2 eq 0) then <row id="{$number}"><value>{$number * 2}</value></row>
  else <row id="{$number}"><value>{$number + 2}</value></row>
};

<rows>{for $number in 1 to 20000 return local:row($number)}</rows>
