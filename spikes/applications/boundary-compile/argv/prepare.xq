import module namespace g="urn:example:argv-language" at "language.xqm";
let $uri := base-uri(/application)
return g:prepare(/application/syntax, doc(resolve-uri(/application/pipeline/project/@stylesheet, $uri))/*,
                 unparsed-text(resolve-uri(/application/syntax/jobs/@grammar, $uri)))
