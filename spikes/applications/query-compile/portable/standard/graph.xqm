module namespace std = "urn:sxml:compiler:standard:graph";

declare %private function std:walk($frontier as node()*, $found as node()*,
                                   $step as function(*)) as node()* {
    let $fresh := (for $node in $frontier return $step($node)) except $found
    return if (empty($fresh)) then $found
           else std:walk($fresh, $found union $fresh, $step)
};

declare function std:transitive-closure($start as node()?, $step as function(*)) as node()* {
    std:walk($start, (), $step)
};
