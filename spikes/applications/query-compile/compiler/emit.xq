import module namespace e="urn:sxml:compiler:emit" at "emit.xqm";
declare variable $target external;
e:emit(/program,string($target))
