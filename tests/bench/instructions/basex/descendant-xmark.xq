for $region in /site/regions/*
return (name($region), count($region/descendant::item),
        count($region/descendant::keyword), count($region/descendant::emph))
