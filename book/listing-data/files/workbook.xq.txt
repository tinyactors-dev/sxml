(: The parts of an OOXML workbook. The build script writes each to the ZIP. :)
declare namespace m = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
declare namespace r = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
declare variable $part as xs:string external;
declare variable $variant as xs:string external := "base";

declare function local:text($address, $value) {
  <m:c r="{$address}" t="inlineStr"><m:is><m:t>{$value}</m:t></m:is></m:c>
};

declare function local:number($address, $value) {
  <m:c r="{$address}"><m:v>{$value}</m:v></m:c>
};

declare function local:formula($address, $value) {
  <m:c r="{$address}"><m:f>{$value}</m:f></m:c>
};

declare function local:schedule-row($row) {
  let $previous := $row - 1
  let $balance := "B" || $row
  let $due := "ROUND(" || $balance || "+D" || $row || ",2)"
  let $extra := if ($variant = "one-off")
                then "+IF(A" || $row || "=$B$6,$B$7,0)" else ""
  return
    <m:row r="{$row}">{
      local:number("A" || $row, $row - 10),
      local:formula($balance, if ($row eq 11) then "B2" else "E" || $previous),
      local:formula("C" || $row, "IF(" || $balance || "=0,0,IF(A" || $row ||
        ">=$B$4," || $due || ",MIN(" || $due || ",ROUND($D$2+$B$5" || $extra || ",2))))"),
      local:formula("D" || $row, "ROUND(" || $balance || "*$B$3/12,2)"),
      local:formula("E" || $row, "MAX(0,ROUND(" || $balance || "+D" || $row || "-C" || $row || ",2))")
    }</m:row>
};

switch ($part)
case "content" return
  <Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
    <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
    <Default Extension="xml" ContentType="application/xml"/>
    <Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>
    <Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>
  </Types>
case "root" return
  <Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
    <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>
  </Relationships>
case "relationships" return
  <Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
    <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>
  </Relationships>
case "workbook" return
  <m:workbook>
    <m:sheets><m:sheet name="Loan" sheetId="1" r:id="rId1"/></m:sheets>
    <m:definedNames>{
      for $binding in (
        ["Principal", "B", 2], ["AnnualRate", "B", 3], ["TermMonths", "B", 4],
        ["MonthlyExtra", "B", 5], ["ScheduledPayment", "D", 2],
        ["PayoffMonth", "D", 3], ["TotalInterest", "D", 4],
        if ($variant = "one-off") then (["ExtraMonth", "B", 6], ["ExtraAmount", "B", 7]) else ()
      )
      return <m:definedName name="{$binding?1}">{"Loan!$" || $binding?2 || "$" || $binding?3}</m:definedName>
    }</m:definedNames>
    <m:calcPr fullCalcOnLoad="1"/>
  </m:workbook>
case "sheet" return
  <m:worksheet>
    <m:cols>
      <m:col min="1" max="1" width="29" customWidth="1"/>
      <m:col min="2" max="2" width="16" customWidth="1"/>
      <m:col min="3" max="3" width="23" customWidth="1"/>
      <m:col min="4" max="5" width="16" customWidth="1"/>
    </m:cols>
    <m:sheetData>
      <m:row r="1">{local:text("A1", "Loan amortization")}</m:row>
      <m:row r="2">{
        local:text("A2", "Principal"), local:number("B2", 240000),
        local:text("C2", "Scheduled payment"),
        local:formula("D2", "IF(B3=0,ROUND(B2/B4,2),ROUND(-PMT(B3/12,B4,B2),2))")
      }</m:row>
      <m:row r="3">{
        local:text("A3", "Annual rate (0.05 = 5%)"), local:number("B3", 0.05),
        local:text("C3", "Payoff month"), local:formula("D3", 'COUNTIF(C11:C370,">0")')
      }</m:row>
      <m:row r="4">{
        local:text("A4", "Term in months"), local:number("B4", 360),
        local:text("C4", "Total interest"), local:formula("D4", "ROUND(SUM(D11:D370),2)")
      }</m:row>
      <m:row r="5">{local:text("A5", "Monthly extra payment"), local:number("B5", 200)}</m:row>
      {
        if ($variant = "one-off") then (
          <m:row r="6">{local:text("A6", "One-off payment month"), local:number("B6", 12)}</m:row>,
          <m:row r="7">{local:text("A7", "One-off payment amount"), local:number("B7", 500)}</m:row>
        ) else ()
      }
      <m:row r="10">{
        local:text("A10", "Month"), local:text("B10", "Opening balance"),
        local:text("C10", "Payment"), local:text("D10", "Interest"), local:text("E10", "Closing balance")
      }</m:row>
      { (11 to 370) ! local:schedule-row(.) }
    </m:sheetData>
  </m:worksheet>
default return error((), "Unknown workbook part " || $part)
