(sum(/descendant::n ! count(ancestor::n)),
 sum(/descendant::m ! count(ancestor-or-self::m)),
 sum(/descendant::n/@id ! count(ancestor::n)),
 sum(/descendant::n ! count(ancestor::absent)))
