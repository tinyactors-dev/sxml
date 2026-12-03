import module namespace pack = "urn:example:pack" at "args.xqm";
pack:parse(/argv/word ! string(.))
