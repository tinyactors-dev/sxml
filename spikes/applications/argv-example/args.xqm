module namespace pack = "urn:example:pack";

declare variable $pack:syntax := doc("app.xml")/application/syntax;
declare variable $pack:count :=
  invisible-xml(unparsed-text(string($pack:syntax/jobs/@grammar)));

declare function pack:error($code, $word, $offset) as element(diagnostic) {
  <diagnostic code="{$code}" word="{$word}" offset="{$offset}"/>
};

declare function pack:jobs($text as xs:string, $word, $offset) as element() {
  let $digits := $pack:count($text)/count
  return
    if (empty($digits)) then pack:error("jobs-syntax", $word, $offset)
    else let $n := xs:integer($digits)
         return if ($n lt xs:integer($pack:syntax/jobs/@min)
                 or $n gt xs:integer($pack:syntax/jobs/@max))
                then pack:error("jobs-range", $word, $offset)
                else <jobs value="{$n}"/>
};

declare function pack:scan($words as xs:string*, $i as xs:integer,
                           $length as xs:integer) as element()* {
  if ($i gt $length) then ()
  else
    let $w := $words[$i]
    let $opt := string($pack:syntax/jobs/@word)
    let $prefix := concat($opt, $pack:syntax/jobs/@separator)
    return
      if ($w eq string($pack:syntax/end/@word)) then
        for $j in ($i + 1) to $length return <file word="{$j}"/>
      else if ($w = $pack:syntax/flag/spelling) then
        (<verbose/>, pack:scan($words, $i + 1, $length))
      else if ($w eq $opt or starts-with($w, $prefix)) then
        if ($w eq $opt and $i eq $length) then
          pack:error("missing-jobs", $i, string-length($opt))
        else
          let $attached := $w ne $opt
          let $j := if ($attached) then $i else $i + 1
          let $value := if ($attached) then substring-after($w, $prefix) else $words[$j]
          (: The option spelling and separator in this package are ASCII. :)
          let $offset := if ($attached) then string-length($prefix) else 0
          let $event := pack:jobs($value, $j, $offset)
          return if ($event/self::diagnostic) then $event
                 else ($event, pack:scan($words, $j + 1, $length))
      else if ($w ne "-" and starts-with($w, "-")) then
        pack:error("unknown-option", $i, 0)
      else (<file word="{$i}"/>, pack:scan($words, $i + 1, $length))
};

declare function pack:parse($words as xs:string*) as element(events) {
  <events default-jobs="{$pack:syntax/jobs/@default}">{
    pack:scan($words, 1, count($words))
  }</events>
};
