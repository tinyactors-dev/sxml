(sum(/descendant::n ! count(ancestor::*)),
 sum(/descendant::m ! count(ancestor-or-self::node())),
 sum(/descendant::n/@id ! count(ancestor-or-self::*)),
 sum(/descendant::n/@id ! count(ancestor-or-self::node())))
