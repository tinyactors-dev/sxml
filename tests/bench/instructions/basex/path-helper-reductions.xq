declare function local:people($document as node()) as element()* {
    $document/site/people/person
};
declare function local:unknown($document as node()) as element()* {
    $document/site/people/unknown
};
(count(local:people(.)), exists(local:people(.)), empty(local:unknown(.)))
