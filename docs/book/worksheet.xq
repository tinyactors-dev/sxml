(: Extract the visible cells from the example worksheet. Values come from
   the same compiled calculation the book's browser demo uses. :)
declare namespace m = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
declare option output:method "json";
declare option output:indent "yes";
declare variable $values as xs:string external;

let $calculated := json-doc($values)
let $rows := /m:worksheet/m:sheetData/m:row
return array {
  for $number in (1 to 5, 10 to 14)
  let $row := $rows[xs:integer(@r) = $number]
  return map {
    "number": $number,
    "cells": array {
      for $column in ("A", "B", "C", "D", "E")
      let $address := $column || $number
      let $cell := $row/m:c[@r = $address]
      return map {
        "address": $address,
        "value": if ($cell/@t = "inlineStr") then string-join($cell/m:is//m:t)
                 else $calculated($address),
        "formula": $cell/m:f ! string(.)
      }
    }
  }
}
