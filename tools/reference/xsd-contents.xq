declare option output:method "json";
declare option output:indent "yes";

declare variable $structures as xs:string external;
declare variable $datatypes as xs:string external;

declare function local:contents($path as xs:string) as map(*) {
  let $document := doc($path, map { "trust-external": true() })
  let $header := $document//*:div[@class = "head"]
  return map {
    "title": normalize-space($header/*:h1),
    "status": normalize-space($header/*:h2),
    "original": string($header/*:dl/*:dd[1]/*:a/@href),
    "sections": array {
      for $heading in ($document//*:h2[*:a/@id = ("abstract", "status")],
                       $document//*:div[@class = "div1"]/*:h2)
      let $id := string($heading/*:a[1]/@id)
      where $id ne ""
      return map { "id": $id, "title": normalize-space($heading) }
    }
  }
};

map {
  "structures": local:contents($structures),
  "datatypes": local:contents($datatypes)
}
