declare function local:weight($node as element()) as xs:integer {
  typeswitch ($node)
    case element(a) return 1
    case element(b) | element(c) return 2
    case element(d) return 3
    case element(e) | element(f) return 4
    case element(g) return 5
    case element(h) return 6
    case element(record) return 7
    default return 0
};
sum(/report/record ! local:weight(.))
