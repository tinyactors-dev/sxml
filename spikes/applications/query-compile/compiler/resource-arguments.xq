declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare variable $sheet external := '';

(: A packaged module may live at a different path from its logical URI. :)
declare function local:dependencies($uri,$source) {
 let $path:=if (starts-with($source,'file:')) then file:path-to-native($source) else ()
 return if (empty($path) or not(doc-available($path))) then ()
 else for $d in doc($path)/*/(xsl:include|xsl:import)[@href]
      let $base:=fold-left($d/ancestor-or-self::*/@xml:base,string($uri),function($b,$s){string(resolve-uri($s,$b))})
      return string(resolve-uri($d/@href,$base))
};
declare function local:visit($pending,$seen,$sources) {
 if (empty($pending)) then $sources
 else let $uri:=$pending[1],
          $source:=if (map:contains($sources,$uri)) then $sources($uri) else $uri
      return if (map:contains($seen,$uri)) then local:visit(tail($pending),$seen,$sources)
        else if (not(starts-with($source,'file:')) or not(file:is-file($source))) then
           local:visit(tail($pending),map:put($seen,$uri,true()),$sources)
        else local:visit((tail($pending),local:dependencies($uri,$source)),map:put($seen,$uri,true()),map:put($sources,$uri,$source))
};
let $explicit:=map:merge(/application/interface/resource ! map:entry(string(@uri),string(@source)),{'duplicates':'reject'}),
    $sources:=if ($sheet='') then $explicit else
        local:visit(local:dependencies($sheet,$sheet),map:entry($sheet,true()),$explicit)
return string(bin:join(
  for $uri in sort(map:keys($sources))
  for $arg in ($uri,file:path-to-native($sources($uri)))
  return (bin:encode-string($arg),xs:hexBinary('00'))))
