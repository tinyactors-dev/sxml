module namespace items = "urn:items";
declare function items:select($group as node()) as element(item)* { $group/item };
