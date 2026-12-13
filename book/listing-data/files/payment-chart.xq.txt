declare default element namespace "http://www.w3.org/2000/svg";
declare option output:indent "yes";
declare variable $data as xs:string external;

let $scenarios := json-doc($data)?*
let $months := max($scenarios ! (array:size(?balances) - 1))
let $principal := max($scenarios?balances?1)
let $x := fn($month) { round(84 + $month * 576 div $months, 1) }
let $y := fn($balance) { round(290 - $balance * 210 div $principal, 1) }
let $colors := ("#285E92", "#A14822")
return
<svg viewBox="0 0 720 365" role="img" aria-labelledby="title description"
     font-family="system-ui, sans-serif" font-size="14">
  <title id="title">How fast does the balance fall?</title>
  <desc id="description">{
    string-join(
      $scenarios ! ("With $" || ?extra || " extra per month the balance reaches zero in month "
        || (array:size(?balances) - 1) || "."),
      " "
    )
  }</desc>
  <rect width="720" height="365" rx="12" fill="#FAF6EE"/>
  <text x="24" y="34" fill="#2A2622" font-size="23" font-weight="600">Balance left to pay</text>
  {
    for $tick in 0 to 4
    let $balance := $principal * $tick div 4
    let $y-tick := $y($balance)
    return (
      <line x1="84" x2="660" y1="{$y-tick}" y2="{$y-tick}" stroke="#DACEB8"/>,
      <text x="72" y="{$y-tick + 5}" text-anchor="end" fill="#5C544B">
        { "$" || format-number($balance div 1000, "0.#") || "k" }
      </text>
    ),
    for $month in (0 to $months)[. mod 60 = 0]
    return <text x="{$x($month)}" y="317" text-anchor="middle" fill="#5C544B">{ $month }</text>,
    for $scenario at $index in $scenarios
    let $points := string-join(
      for $balance at $position in $scenario?balances?*
      return $x($position - 1) || "," || $y($balance),
      " "
    )
    let $payoff := array:size($scenario?balances) - 1
    let $color := $colors[$index]
    let $legend := 24 + ($index - 1) * 315
    return (
      <polyline points="{$points}" fill="none" stroke="{$color}" stroke-width="3"
                stroke-dasharray="{if ($index = 1) then 'none' else '8 5'}"/>,
      <circle cx="{$x($payoff)}" cy="290" r="5" fill="{$color}"/>,
      <text x="{$legend}" y="54" fill="{$color}" font-weight="600">
        { "$" || $scenario?extra || " extra per month · " || $payoff || " months" }
      </text>
    )
  }
  <text x="372" y="344" text-anchor="middle" fill="#5C544B">Months since first balance</text>
</svg>
