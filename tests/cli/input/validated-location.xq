import schema default element namespace "" at "schematron/order.xsd";

let $validated := validate { . }
return (
  location($validated//line[1])?line-number,
  location($validated//line[1])?column-number,
  empty(location($validated//line[1]))
)
