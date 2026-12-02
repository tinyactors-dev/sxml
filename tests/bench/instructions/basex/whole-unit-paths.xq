import module namespace items = "urn:items" at "whole-unit-items.xqm";
declare function local:front($group as node()) as element(item)* { local:middle($group) };
declare function local:middle($group as node()) as element()* { items:select($group) };
let $group := /root/group
return (count(local:front($group)), exists(local:front($group)),
        empty(local:front(<group/>)),
        local:front($group)[last()] is $group/item[last()])
