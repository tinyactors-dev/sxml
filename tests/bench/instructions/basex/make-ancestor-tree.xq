"<r>" ||
string-join((1 to 1040) ! (if (. mod 2 = 0) then '<n id="a"><m/>' else "<m><n/>")) ||
string-join(reverse(1 to 1040) ! (if (. mod 2 = 0) then "</n>" else "</m>")) ||
"</r>"
