declare namespace m = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
declare option output:method "json";

map:merge(/m:worksheet/m:sheetData/m:row/m:c[m:v and (not(@t) or @t = "n")] !
  map:entry(string(@r), xs:double(m:v)))
