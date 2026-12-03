import module namespace pack="urn:example:pack" at "args.xqm";
declare variable $case external;
let $events := pack:parse(json-doc($case)?words?*)
let $result := transform(map{"source-node":document {$events},"stylesheet-node":doc("result.xsl")})?output/*
return serialize(if ($result/self::diagnostic)
  then map{"tag":"err","val":map{"code":string($result/@code),"word":xs:integer($result/@word),"offset":xs:integer($result/@offset)}}
  else map{"tag":"ok","val":map{"verbose":xs:boolean($result/@verbose),"jobs":xs:integer($result/@jobs),
       "files":array{$result/file/@word ! xs:integer(.)}}}, map{"method":"json"})
