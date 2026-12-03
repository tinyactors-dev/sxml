declare variable $id as xs:string external;
string-join(/osm/node[@id = $id]/@id ! string(.), "")
