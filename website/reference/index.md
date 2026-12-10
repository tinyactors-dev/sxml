---
title: Function reference
outline: [2, 2]
---

# Function reference

Every function sxml implements or that a specification it follows defines, one page each: the signature, a short summary for developers, examples whose output is what sxml prints, and the evidence that the implementation conforms.

This page is generated (`tools/reference/build.py`) from the specifications' function catalogs, the functions sxml registers and a run of the W3C QT4 test suite. The same data is machine-readable: [functions.xml](/reference/functions.xml) ([schema](/reference/functions.xsd)).

## Language guides and references

Try a runnable example and look up the syntax you need.

- [XPath](/reference/xpath)
- [XPath language reference](/reference/xpath-reference/)
- [XQuery](/reference/xquery)
- [XSLT](/reference/xslt)
- [XSLT language reference](/reference/xslt-reference/)
- [XSD](/reference/xsd)

## Progress

In the table of contents, a dot's colour is the status: <span class="ref-dot ref-dot-complete"></span>complete, <span class="ref-dot ref-dot-partial"></span>partial, <span class="ref-dot ref-dot-missing"></span>not implemented; a hollow dot (<span class="ref-dot ref-dot-complete ref-dot-undocumented"></span>) is a function not documented yet.

- **Implemented:** <span class="ref-bar"><span style="width: 100%"></span></span> 420 / 420 (100 %)
- **Complete** (matching signature and no implementation failures in the evidence): <span class="ref-bar"><span style="width: 100%"></span></span> 420 / 420 (100 %)
- **Documented:** <span class="ref-bar"><span style="width: 100%"></span></span> 420 / 420 (100 %)

Status considers every run. Function pages show counts from the broadest run of each test set and explain each audited discrepancy excluded from the implementation status.

| Group | Functions | Implemented | Complete | Partial | Not implemented | Documented |
|---|--:|--:|--:|--:|--:|--:|
| F&O 4.0 | 305 | 305 | 305 | 0 | 0 | 305 |
| XSLT 4.0 | 26 | 26 | 26 | 0 | 0 | 26 |
| EXPath Binary 4.0 | 33 | 33 | 33 | 0 | 0 | 33 |
| EXPath File 4.0 | 38 | 38 | 38 | 0 | 0 | 38 |
| sxml extensions | 18 | 18 | 18 | 0 | 0 | 18 |
| **All** | **420** | **420** | **420** | **0** | **0** | **420** |

QT4 evidence: XP40 at commit `877dab1466dd` of 2026-11-30; XQ40 at commit `877dab1466dd` of 2026-11-30; XT40 at commit `877dab1466dd` of 2026-11-30. Specifications: qt4cg/qtspecs at `87d8fcce665d`.

## History

| Date | Functions | Implemented | Complete | Documented |
|---|--:|--:|--:|--:|
| 2026-12-10 | 420 | 420 | 420 | 420 |
| 2026-11-30 | 408 | 408 | 408 | 408 |
| 2026-11-30 | 408 | 408 | 382 | 408 |
| 2026-11-30 | 408 | 408 | 380 | 408 |
| 2026-11-30 | 408 | 408 | 384 | 408 |
| 2026-11-29 | 408 | 408 | 383 | 408 |
| 2026-11-29 | 408 | 406 | 381 | 408 |
| 2026-11-28 | 408 | 406 | 375 | 408 |
| 2026-11-28 | 408 | 406 | 375 | 387 |
| 2026-11-28 | 408 | 406 | 373 | 3 |
| 2026-11-28 | 408 | 405 | 372 | 3 |
| 2026-11-28 | 408 | 405 | 371 | 3 |
| 2026-11-28 | 408 | 405 | 382 | 0 |
| 2026-11-28 | 408 | 405 | 386 | 0 |
| 2026-11-28 | 408 | 405 | 393 | 0 |
| 2026-11-28 | 408 | 394 | 382 | 0 |
| 2026-11-28 | 408 | 394 | 318 | 0 |
| 2026-11-28 | 408 | 394 | 311 | 0 |

## All functions

### F&O 4.0

| Function | Status | Documented | Summary |
|---|---|---|---|
| [fn:empty](/reference/fn/empty) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a sequence has no items at all: `true` for `()`, `false` for anything else, even an empty string or an … |
| [fn:exists](/reference/fn/exists) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a sequence has at least one item: the opposite of `empty`. |
| [fn:foot](/reference/fn/foot) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the last item of a sequence, or `()` when the sequence is empty. |
| [fn:head](/reference/fn/head) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the first item of a sequence, or `()` when the sequence is empty. |
| [fn:identity](/reference/fn/identity) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns its argument unchanged. |
| [fn:insert-before](/reference/fn/insert-before) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a copy of a sequence with other items inserted before a given position; a position past the end appends … |
| [fn:insert-separator](/reference/fn/insert-separator) | <span class="ref-badge ref-complete">Complete</span> | yes | Puts a separator between each pair of adjacent items of a sequence; the separator may be any items, including nodes. |
| [fn:items-at](/reference/fn/items-at) | <span class="ref-badge ref-complete">Complete</span> | yes | Picks the items at the given positions, in the order the positions are listed; positions out of range are skipped. |
| [fn:remove](/reference/fn/remove) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a sequence without the items at the given positions; positions out of range are ignored. |
| [fn:replicate](/reference/fn/replicate) | <span class="ref-badge ref-complete">Complete</span> | yes | Repeats a sequence a given number of times, end to end. |
| [fn:reverse](/reference/fn/reverse) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the items of a sequence in reverse order. |
| [fn:slice](/reference/fn/slice) | <span class="ref-badge ref-complete">Complete</span> | yes | Selects items by a start position, an inclusive end position and a step, as Python's slices do; negative positions … |
| [fn:subsequence](/reference/fn/subsequence) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a contiguous run of items given a start position and an optional length; without a length, it runs to the end. |
| [fn:tail](/reference/fn/tail) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns every item of a sequence except the first; `()` when the sequence has one item or none. |
| [fn:trunk](/reference/fn/trunk) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns every item of a sequence except the last; `()` when the sequence has one item or none. |
| [fn:unordered](/reference/fn/unordered) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the items of a sequence in an order the processor may choose, telling it that the order does not matter. |
| [fn:void](/reference/fn/void) | <span class="ref-badge ref-complete">Complete</span> | yes | Ignores its argument and returns the empty sequence. |
| [fn:atomic-equal](/reference/fn/atomic-equal) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether two atomic values are the same value, by the rules maps use for their keys: any two values can be … |
| [fn:compare](/reference/fn/compare) | <span class="ref-badge ref-complete">Complete</span> | yes | Orders two atomic values: returns -1, 0 or 1 as the first is less than, equal to or greater than the second. Strings … |
| [fn:contains-subsequence](/reference/fn/contains-subsequence) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a sequence contains another sequence as an unbroken run of adjacent items, compared with `deep-equal` … |
| [fn:deep-equal](/reference/fn/deep-equal) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether two sequences hold the same items in the same order, comparing nodes by their names, attributes and … |
| [fn:distinct-values](/reference/fn/distinct-values) | <span class="ref-badge ref-complete">Complete</span> | yes | Removes duplicate atomic values from a sequence, keeping the first of each set of equal values, in the order they … |
| [fn:duplicate-values](/reference/fn/duplicate-values) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the atomic values that occur more than once in a sequence, each once, in the order of their second occurrence. |
| [fn:ends-with-subsequence](/reference/fn/ends-with-subsequence) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a sequence ends with the items of another sequence, compared with `deep-equal` or with a function you … |
| [fn:index-of](/reference/fn/index-of) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the positions at which a value occurs in a sequence of atomic values, in ascending order; `()` when it does … |
| [fn:starts-with-subsequence](/reference/fn/starts-with-subsequence) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a sequence begins with the items of another sequence, compared with `deep-equal` or with a function … |
| [fn:exactly-one](/reference/fn/exactly-one) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns its argument if it is exactly one item, and raises `FORG0005` if it is empty or has more than one. |
| [fn:one-or-more](/reference/fn/one-or-more) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns its argument if it has at least one item, and raises `FORG0004` if it is the empty sequence. |
| [fn:zero-or-one](/reference/fn/zero-or-one) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns its argument if it has at most one item, and raises `FORG0003` if it has more. |
| [fn:count](/reference/fn/count) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the number of items in a sequence. |
| [fn:all-equal](/reference/fn/all-equal) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether all the atomic values of a sequence are equal to one another; `true` for the empty sequence and for … |
| [fn:all-different](/reference/fn/all-different) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether no two atomic values of a sequence are equal; `true` for the empty sequence and for one value. |
| [fn:avg](/reference/fn/avg) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the mean of a sequence of numbers or of durations; `()` for the empty sequence. |
| [fn:max](/reference/fn/max) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the largest of a sequence of comparable atomic values: numbers, strings (by collation), dates, times or … |
| [fn:min](/reference/fn/min) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the smallest of a sequence of comparable atomic values: numbers, strings (by collation), dates, times or … |
| [fn:sum](/reference/fn/sum) | <span class="ref-badge ref-complete">Complete</span> | yes | Adds up a sequence of numbers or of durations of one kind. The empty sequence gives 0, or the second argument when … |
| [fn:apply](/reference/fn/apply) | <span class="ref-badge ref-complete">Complete</span> | yes | Calls a function with its arguments taken from the members of an array: the first member is the first argument, and … |
| [fn:do-until](/reference/fn/do-until) | <span class="ref-badge ref-complete">Complete</span> | yes | Applies a function to a value repeatedly and stops as soon as a condition on the new value is true; the action … |
| [fn:drop-while](/reference/fn/drop-while) | <span class="ref-badge ref-complete">Complete</span> | yes | Skips the leading items of a sequence for which a condition holds and returns the rest, from the first item that … |
| [fn:every](/reference/fn/every) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a condition holds for every item of a sequence; without a condition, whether every item is true by its … |
| [fn:filter](/reference/fn/filter) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the items of a sequence for which a predicate function returns `true`, in their original order. |
| [fn:fold-left](/reference/fn/fold-left) | <span class="ref-badge ref-complete">Complete</span> | yes | Combines the items of a sequence from left to right: starting from an initial value, it calls a function with the … |
| [fn:fold-right](/reference/fn/fold-right) | <span class="ref-badge ref-complete">Complete</span> | yes | Combines the items of a sequence from right to left: starting from an initial value, it calls a function with each … |
| [fn:for-each](/reference/fn/for-each) | <span class="ref-badge ref-complete">Complete</span> | yes | Calls a function on each item of a sequence and returns all the results, in order, as one sequence. |
| [fn:for-each-pair](/reference/fn/for-each-pair) | <span class="ref-badge ref-complete">Complete</span> | yes | Walks two sequences side by side, calling a function on the first items of both, then the second items, and so on, … |
| [fn:generate](/reference/fn/generate) | <span class="ref-badge ref-complete">Complete</span> | yes | Produces a sequence from an initial item and a step function. Each step receives the current item and its position, … |
| [fn:highest](/reference/fn/highest) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the items of a sequence whose key is the largest; all of them when several tie. The key is the item's … |
| [fn:index-where](/reference/fn/index-where) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the positions of the items of a sequence for which a predicate is true, in ascending order. |
| [fn:lowest](/reference/fn/lowest) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the items of a sequence whose key is the smallest; all of them when several tie. The key is the item's … |
| [fn:partial-apply](/reference/fn/partial-apply) | <span class="ref-badge ref-complete">Complete</span> | yes | Fixes some arguments of a function, given as a map from argument position to value, and returns a function of the … |
| [fn:partition](/reference/fn/partition) | <span class="ref-badge ref-complete">Complete</span> | yes | Splits a sequence into consecutive groups, returned as arrays: a new group starts at each item for which a function, … |
| [fn:scan](/reference/fn/scan) | <span class="ref-badge ref-complete">Complete</span> | yes | Works like `fold-left` but returns every intermediate result, the initial value first, each wrapped in an array. |
| [fn:some](/reference/fn/some) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a condition holds for at least one item of a sequence; without a condition, whether any item is true … |
| [fn:sort](/reference/fn/sort) | <span class="ref-badge ref-complete">Complete</span> | yes | Sorts a sequence in ascending order, by the items' atomized values or by a key function; strings use a collation, … |
| [fn:sort-by](/reference/fn/sort-by) | <span class="ref-badge ref-complete">Complete</span> | yes | Sorts a sequence by one or more sort keys, each a record with a `key` function, an `order` (`"ascending"` or … |
| [fn:sort-with](/reference/fn/sort-with) | <span class="ref-badge ref-complete">Complete</span> | yes | Sorts a sequence with comparator functions that take two items and return a negative, zero or positive integer; … |
| [fn:take-while](/reference/fn/take-while) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the leading items of a sequence for which a condition holds, stopping at the first item that fails it. |
| [fn:transitive-closure](/reference/fn/transitive-closure) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns every node reachable from a start node by applying a step function one or more times, in document order and … |
| [fn:while-do](/reference/fn/while-do) | <span class="ref-badge ref-complete">Complete</span> | yes | Applies a function to a value repeatedly as long as a condition holds, testing before each step, and returns the … |
| [fn:true](/reference/fn/true) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the boolean value true. XPath has no literal for it, so `true()` is how you write the constant. |
| [fn:false](/reference/fn/false) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the boolean value false. XPath has no literal for it, so `false()` is how you write the constant. |
| [fn:boolean](/reference/fn/boolean) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the effective boolean value of a sequence: false for the empty sequence, a zero or NaN number, an empty … |
| [fn:not](/reference/fn/not) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns true when the effective boolean value of its argument is false, and false when it is true: the negation of … |
| [fn:divide-decimals](/reference/fn/divide-decimals) | <span class="ref-badge ref-complete">Complete</span> | yes | Divides two decimals and returns a map with the `quotient`, truncated toward zero at the given number of decimal … |
| [fn:abs](/reference/fn/abs) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the absolute value of a number, keeping its numeric type: an `xs:integer` stays an `xs:integer`, a … |
| [fn:ceiling](/reference/fn/ceiling) | <span class="ref-badge ref-complete">Complete</span> | yes | Rounds a number up to the nearest whole number, toward positive infinity, keeping its numeric type. |
| [fn:floor](/reference/fn/floor) | <span class="ref-badge ref-complete">Complete</span> | yes | Rounds a number down to the nearest whole number, toward negative infinity, keeping its numeric type. |
| [fn:round](/reference/fn/round) | <span class="ref-badge ref-complete">Complete</span> | yes | Rounds a number to a given number of decimal places (whole numbers by default, tens or hundreds with a negative … |
| [fn:round-half-to-even](/reference/fn/round-half-to-even) | <span class="ref-badge ref-complete">Complete</span> | yes | Rounds a number to a given number of decimal places, sending a value exactly halfway to the neighbour whose last … |
| [fn:is-NaN](/reference/fn/is-NaN) | <span class="ref-badge ref-complete">Complete</span> | yes | Tests whether a value is the floating-point NaN ("not a number"), the value `number()` returns for text that is not … |
| [fn:number](/reference/fn/number) | <span class="ref-badge ref-complete">Complete</span> | yes | Converts a value to an `xs:double`, returning NaN instead of raising an error when it cannot be converted. Without … |
| [fn:parse-integer](/reference/fn/parse-integer) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads an integer written in any base from 2 to 36, such as hexadecimal or binary, ignoring whitespace and … |
| [fn:format-integer](/reference/fn/format-integer) | <span class="ref-badge ref-complete">Complete</span> | yes | Formats an integer as text by a picture: padded digits, grouping separators, Roman numerals, letters, words, … |
| [fn:format-number](/reference/fn/format-number) | <span class="ref-badge ref-complete">Complete</span> | yes | Formats a number as text by a picture such as `"#,##0.00"`: minimum digits, decimal places, grouping, percent and … |
| [math:pi](/reference/math/pi) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns π, the ratio of a circle's circumference to its diameter, as the closest `xs:double`. |
| [math:e](/reference/math/e) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns Euler's number e, the base of the natural logarithm, as the closest `xs:double`. |
| [math:acos](/reference/math/acos) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the arc cosine of a number: the angle in radians, from 0 to π, whose cosine it is. |
| [math:asin](/reference/math/asin) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the arc sine of a number: the angle in radians, from -π/2 to π/2, whose sine it is. |
| [math:atan](/reference/math/atan) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the arc tangent of a number: the angle in radians, between -π/2 and π/2, whose tangent it is. |
| [math:atan2](/reference/math/atan2) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the angle in radians, from -π to π, between the positive x-axis and the point (`$x`, `$y`). Note the order: … |
| [math:cos](/reference/math/cos) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the cosine of an angle given in radians. |
| [math:cosh](/reference/math/cosh) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the hyperbolic cosine of a number, (e^x + e^-x) / 2. |
| [math:exp](/reference/math/exp) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns e raised to the given power, the inverse of `math:log`. |
| [math:exp10](/reference/math/exp10) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns 10 raised to the given power, which may be negative or fractional; the inverse of `math:log10`. |
| [math:log](/reference/math/log) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the natural logarithm (base e) of a number. |
| [math:log10](/reference/math/log10) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the base-10 logarithm of a number. |
| [math:pow](/reference/math/pow) | <span class="ref-badge ref-complete">Complete</span> | yes | Raises a number to a power, which may be negative or fractional, and returns an `xs:double`. |
| [math:sin](/reference/math/sin) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the sine of an angle given in radians. |
| [math:sinh](/reference/math/sinh) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the hyperbolic sine of a number, (e^x - e^-x) / 2. |
| [math:sqrt](/reference/math/sqrt) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the non-negative square root of a number as an `xs:double`. |
| [math:tan](/reference/math/tan) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the tangent of an angle given in radians. |
| [math:tanh](/reference/math/tanh) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the hyperbolic tangent of a number, `sinh(x) div cosh(x)`, a value between -1 and 1. |
| [fn:random-number-generator](/reference/fn/random-number-generator) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a random number generator as a record: `number`, a double from 0 up to 1, `next()` for the following … |
| [fn:codepoint-equal](/reference/fn/codepoint-equal) | <span class="ref-badge ref-complete">Complete</span> | yes | Compares two strings character by character, by Unicode codepoint, ignoring the default collation; returns the empty … |
| [fn:collation](/reference/fn/collation) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a Unicode Collation Algorithm collation URI from a map of properties such as `lang`, `strength` and … |
| [fn:collation-available](/reference/fn/collation-available) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether sxml recognizes a collation URI, so that a query can choose a fallback before a call that would fail … |
| [fn:collation-key](/reference/fn/collation-key) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns a string into an opaque `xs:base64Binary` key such that two strings that the collation considers equal get … |
| [fn:contains-token](/reference/fn/contains-token) | <span class="ref-badge ref-complete">Complete</span> | yes | Tests whether a whitespace-separated list of tokens, such as an HTML `class` attribute, contains a given token as a … |
| [fn:char](/reference/fn/char) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the character for a codepoint, an HTML5 entity name such as `"nbsp"` or `"eacute"`, or one of the escapes … |
| [fn:characters](/reference/fn/characters) | <span class="ref-badge ref-complete">Complete</span> | yes | Splits a string into a sequence of one-character strings, one per Unicode codepoint. |
| [fn:graphemes](/reference/fn/graphemes) | <span class="ref-badge ref-complete">Complete</span> | yes | Splits a string into its user-perceived characters (extended grapheme clusters of Unicode UAX #29): a letter with … |
| [fn:codepoints-to-string](/reference/fn/codepoints-to-string) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a string from a sequence of Unicode codepoints, the inverse of `string-to-codepoints`. |
| [fn:string-to-codepoints](/reference/fn/string-to-codepoints) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the Unicode codepoint of each character of a string, as a sequence of integers. |
| [fn:concat](/reference/fn/concat) | <span class="ref-badge ref-complete">Complete</span> | yes | Joins the string values of its arguments, in order, into one string; numbers, dates and nodes are converted to … |
| [fn:string-join](/reference/fn/string-join) | <span class="ref-badge ref-complete">Complete</span> | yes | Joins the items of a sequence into one string, converting each to a string and putting the separator, if one is … |
| [fn:pad-string](/reference/fn/pad-string) | <span class="ref-badge ref-complete">Complete</span> | yes | Extends a value to a given number of characters by adding a padding string at its end, its start or both sides; a … |
| [fn:substring](/reference/fn/substring) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the part of a string that starts at a given character position, counting from 1, and runs to the end or for … |
| [fn:index-of-substring](/reference/fn/index-of-substring) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the character position of every place where a substring starts in a string, in ascending order, including … |
| [fn:string-length](/reference/fn/string-length) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the number of characters (Unicode codepoints) in a value's string form; with no argument, in the string … |
| [fn:normalize-space](/reference/fn/normalize-space) | <span class="ref-badge ref-complete">Complete</span> | yes | Removes leading and trailing whitespace and collapses every inner run of spaces, tabs and line breaks to a single space. |
| [fn:trim-space](/reference/fn/trim-space) | <span class="ref-badge ref-complete">Complete</span> | yes | Removes whitespace from the start, the end or both ends of a string, leaving the whitespace between other characters … |
| [fn:normalize-unicode](/reference/fn/normalize-unicode) | <span class="ref-badge ref-complete">Complete</span> | yes | Rewrites a string into a Unicode normalization form (NFC by default, or NFD, NFKC, NFKD, FULLY-NORMALIZED), so that … |
| [fn:upper-case](/reference/fn/upper-case) | <span class="ref-badge ref-complete">Complete</span> | yes | Converts every letter of a string to upper case with Unicode's full case mappings, which may change its length: "ß" … |
| [fn:lower-case](/reference/fn/lower-case) | <span class="ref-badge ref-complete">Complete</span> | yes | Converts every letter of a string to lower case with Unicode's full case mappings, independent of language. |
| [fn:translate](/reference/fn/translate) | <span class="ref-badge ref-complete">Complete</span> | yes | Replaces characters one for one: each character of the second argument is replaced by the character at the same … |
| [fn:hash](/reference/fn/hash) | <span class="ref-badge ref-complete">Complete</span> | yes | Computes a digest or checksum of a string (as UTF-8) or of binary data, with MD5 by default or SHA-1, SHA-256, … |
| [fn:contains](/reference/fn/contains) | <span class="ref-badge ref-complete">Complete</span> | yes | Tests whether a string contains another anywhere, as a run of characters, by codepoints or under a collation. |
| [fn:starts-with](/reference/fn/starts-with) | <span class="ref-badge ref-complete">Complete</span> | yes | Tests whether a string begins with another, by codepoints or under a collation. |
| [fn:ends-with](/reference/fn/ends-with) | <span class="ref-badge ref-complete">Complete</span> | yes | Tests whether a string ends with another, by codepoints or under a collation. |
| [fn:substring-before](/reference/fn/substring-before) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the part of a string before the first occurrence of a separator, or `""` when the separator does not occur. |
| [fn:substring-after](/reference/fn/substring-after) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the part of a string after the first occurrence of a separator, or `""` when the separator does not occur. |
| [fn:substring-before-last](/reference/fn/substring-before-last) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the part of a string before the last occurrence of a separator, or `""` when the separator does not occur. |
| [fn:substring-after-last](/reference/fn/substring-after-last) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the part of a string after the last occurrence of a separator, or `""` when the separator does not occur. |
| [fn:matches](/reference/fn/matches) | <span class="ref-badge ref-complete">Complete</span> | yes | Tests whether a string contains a match for a regular expression, with optional flags such as `i` for … |
| [fn:replace](/reference/fn/replace) | <span class="ref-badge ref-complete">Complete</span> | yes | Replaces every match of a regular expression in a string, either with a replacement string that can refer to … |
| [fn:tokenize](/reference/fn/tokenize) | <span class="ref-badge ref-complete">Complete</span> | yes | Splits a string into a sequence of strings at each match of a regular expression; with no pattern, it splits at runs … |
| [fn:analyze-string](/reference/fn/analyze-string) | <span class="ref-badge ref-complete">Complete</span> | yes | Splits a string by a regular expression into an `fn:analyze-string-result` element whose `fn:match` and … |
| [fn:matching-segments](/reference/fn/matching-segments) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns one map per match of a regular expression in a string, with the matched `substring`, its `position`, and its … |
| [fn:regex](/reference/fn/regex) | <span class="ref-badge ref-complete">Complete</span> | yes | Checks a regular expression and its flags once and returns a record of functions that apply it: `matches`, … |
| [fn:decode-from-uri](/reference/fn/decode-from-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Replaces the `%XX` escapes in a string with the characters they encode, reading the escaped bytes as UTF-8; the … |
| [fn:encode-for-uri](/reference/fn/encode-for-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Percent-encodes every character of a string except letters, digits and `-_.~`, so that the string can be put safely … |
| [fn:escape-html-uri](/reference/fn/escape-html-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Percent-encodes, as UTF-8, every character outside printable ASCII and leaves everything else alone, spaces … |
| [fn:iri-to-uri](/reference/fn/iri-to-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns an IRI into a URI by percent-encoding, as UTF-8, the characters a URI may not contain: non-ASCII and control … |
| [fn:resolve-uri](/reference/fn/resolve-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Resolves a relative URI reference against a base URI, as a browser resolves a link, and returns the absolute result … |
| [fn:parse-uri](/reference/fn/parse-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Splits a URI, or a file name, into a map of its parts: `scheme`, `host`, `port`, `path`, `query`, `fragment`, and … |
| [fn:build-uri](/reference/fn/build-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Puts a URI together from a map of its parts, the inverse of `parse-uri`, percent-encoding `path-segments` and … |
| [fn:years-from-duration](/reference/fn/years-from-duration) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the years component of a duration after its months are carried into years, so `P20Y15M` gives 21; negative … |
| [fn:months-from-duration](/reference/fn/months-from-duration) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the months component, 0 to 11 (or 0 to -11 for a negative duration), left after whole years are taken out of … |
| [fn:days-from-duration](/reference/fn/days-from-duration) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the days component of a duration, with hours, minutes and seconds carried into days first, so `P3DT55H` gives 5. |
| [fn:hours-from-duration](/reference/fn/hours-from-duration) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the hours component of a duration, 0 to 23 (negative for a negative duration), after its seconds and minutes … |
| [fn:minutes-from-duration](/reference/fn/minutes-from-duration) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the minutes component of a duration, 0 to 59 (negative for a negative duration), after whole hours are taken … |
| [fn:seconds-from-duration](/reference/fn/seconds-from-duration) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the seconds component of a duration as an `xs:decimal`, fractions included, after whole minutes are taken … |
| [fn:seconds](/reference/fn/seconds) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns a number of seconds, fractions allowed, into an `xs:dayTimeDuration`. |
| [fn:duration-to-seconds](/reference/fn/duration-to-seconds) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the whole length of an `xs:dayTimeDuration` in seconds, as an `xs:decimal`, fractions and sign included. |
| [fn:dateTime](/reference/fn/dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Joins an `xs:date` and an `xs:time` into one `xs:dateTime`, carrying over the timezone that either of them has. |
| [fn:build-dateTime](/reference/fn/build-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a date, time or Gregorian value from a map of its parts (`year`, `month`, `day`, `hours`, `minutes`, … |
| [fn:unix-dateTime](/reference/fn/unix-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Converts a Unix timestamp in milliseconds to an `xs:dateTimeStamp` in UTC; with no argument it returns the epoch, … |
| [fn:year-from-dateTime](/reference/fn/year-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the year of a date or time value as an `xs:integer`. In 4.0 it takes any of the date and time types, so it … |
| [fn:month-from-dateTime](/reference/fn/month-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the month of a date or time value as an integer from 1 to 12. In 4.0 it accepts every date and time type, … |
| [fn:day-from-dateTime](/reference/fn/day-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the day of the month of a date or time value, from 1 to 31, as it reads in the value's own timezone. In 4.0 … |
| [fn:hours-from-dateTime](/reference/fn/hours-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the hour of a date or time value, from 0 to 23, in the value's own timezone. In 4.0 it also reads an … |
| [fn:minutes-from-dateTime](/reference/fn/minutes-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the minutes of a date or time value, from 0 to 59, as written in the value's own timezone. In 4.0 it accepts … |
| [fn:seconds-from-dateTime](/reference/fn/seconds-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the seconds of a date or time value as an `xs:decimal`, fractional part included. In 4.0 it accepts every … |
| [fn:timezone-from-dateTime](/reference/fn/timezone-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the timezone written in a date or time value as an `xs:dayTimeDuration` offset from UTC, or the empty … |
| [fn:year-from-date](/reference/fn/year-from-date) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the year of an `xs:date` as an integer: year `0000` is 1 BCE, and earlier years are negative. |
| [fn:month-from-date](/reference/fn/month-from-date) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the month of an `xs:date` as an integer from 1 to 12. |
| [fn:day-from-date](/reference/fn/day-from-date) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the day of the month of an `xs:date`, from 1 to 31. |
| [fn:days-in-month](/reference/fn/days-in-month) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns how many days the month of a date, dateTime or year-month has: 28, 29, 30 or 31, with February's leap years … |
| [fn:timezone-from-date](/reference/fn/timezone-from-date) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the timezone of an `xs:date` as an `xs:dayTimeDuration` offset from UTC, or the empty sequence for a date … |
| [fn:hours-from-time](/reference/fn/hours-from-time) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the hour of an `xs:time`, from 0 to 23, in the time's own timezone. |
| [fn:minutes-from-time](/reference/fn/minutes-from-time) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the minutes of an `xs:time`, from 0 to 59. |
| [fn:seconds-from-time](/reference/fn/seconds-from-time) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the seconds of an `xs:time` as an `xs:decimal`, keeping the fraction of a second. |
| [fn:timezone-from-time](/reference/fn/timezone-from-time) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the timezone of an `xs:time` as an `xs:dayTimeDuration` offset from UTC, or the empty sequence when it has none. |
| [fn:parts-of-dateTime](/reference/fn/parts-of-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Takes a date, time or Gregorian value apart into a map with the keys `year`, `month`, `day`, `hours`, `minutes`, … |
| [fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone) | <span class="ref-badge ref-complete">Complete</span> | yes | Expresses an `xs:dateTime` in another timezone. A value with a timezone keeps its instant and gets a new local time; … |
| [fn:adjust-date-to-timezone](/reference/fn/adjust-date-to-timezone) | <span class="ref-badge ref-complete">Complete</span> | yes | Gives an `xs:date` another timezone. A date with a timezone is read as its first instant, midnight, and moved, so … |
| [fn:adjust-time-to-timezone](/reference/fn/adjust-time-to-timezone) | <span class="ref-badge ref-complete">Complete</span> | yes | Gives an `xs:time` another timezone: a time with a timezone is converted to the same moment's clock time there, … |
| [fn:civil-timezone](/reference/fn/civil-timezone) | <span class="ref-badge ref-complete">Complete</span> | yes | Looks up the UTC offset a place uses at a given moment, from the IANA timezone database, so summer time is taken … |
| [fn:format-dateTime](/reference/fn/format-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Formats an `xs:dateTime` as text from a picture string such as `"[D] [MNn] [Y]"`: each bracketed marker names a … |
| [fn:format-date](/reference/fn/format-date) | <span class="ref-badge ref-complete">Complete</span> | yes | Formats an `xs:date` as text from a picture string, with the same markers as `format-dateTime` for the year, month, … |
| [fn:format-time](/reference/fn/format-time) | <span class="ref-badge ref-complete">Complete</span> | yes | Formats an `xs:time` as text from a picture string, with the same markers as `format-dateTime` for hours, minutes, … |
| [fn:parse-ietf-date](/reference/fn/parse-ietf-date) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a date in the formats of HTTP and e-mail headers, such as `"Sat, 28 Nov 2026 09:30:00 GMT"`, and returns it as … |
| [fn:QName](/reference/fn/QName) | <span class="ref-badge ref-complete">Complete</span> | yes | Makes an `xs:QName` from a namespace URI and a name that may carry a prefix, without needing that prefix to be … |
| [fn:parse-QName](/reference/fn/parse-QName) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns the text of a name, `item`, `prefix:item` or `Q{uri}item`, into an `xs:QName`, resolving a prefix against the … |
| [fn:resolve-QName](/reference/fn/resolve-QName) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns a `prefix:local` string into an `xs:QName` by looking the prefix up in the namespaces in scope on a given element. |
| [fn:prefix-from-QName](/reference/fn/prefix-from-QName) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the prefix of an `xs:QName`, as an `xs:NCName`, or the empty sequence when the name has none. |
| [fn:local-name-from-QName](/reference/fn/local-name-from-QName) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the local part of an `xs:QName`, the name without prefix or namespace, as an `xs:NCName`. |
| [fn:namespace-uri-from-QName](/reference/fn/namespace-uri-from-QName) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the namespace URI of an `xs:QName`, as an `xs:anyURI`; the zero-length URI when the name is in no namespace. |
| [fn:expanded-QName](/reference/fn/expanded-QName) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes an `xs:QName` as `Q{uri}local`, the text form that names it without depending on any prefix. |
| [fn:base-uri](/reference/fn/base-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the URI that relative references inside a node are resolved against: its `xml:base` attributes, resolved up … |
| [fn:document-uri](/reference/fn/document-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the URI a document node was loaded from, or the empty sequence for anything else: a document built in the … |
| [fn:location](/reference/fn/location) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns where a parsed node sits in its source text, as a record of `system-id`, `public-id`, `line-number` and … |
| [fn:nilled](/reference/fn/nilled) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether an element has been marked nil by schema validation: `true` for a nillable element carrying … |
| [fn:node-name](/reference/fn/node-name) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the name of an element, attribute or processing instruction as an `xs:QName`, keeping its prefix and … |
| [fn:string](/reference/fn/string) | <span class="ref-badge ref-complete">Complete</span> | yes | Converts one item to an `xs:string`: a node gives its string value (all its descendant text, concatenated), an … |
| [fn:data](/reference/fn/data) | <span class="ref-badge ref-complete">Complete</span> | yes | Atomizes a sequence: nodes are replaced by their typed values, arrays are flattened into their members' atomic … |
| [fn:has-children](/reference/fn/has-children) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns `true` if a node has at least one child node of any kind (element, text, comment or processing instruction); … |
| [fn:in-scope-namespaces](/reference/fn/in-scope-namespaces) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns every namespace binding in force on an element as a map from prefix to namespace URI, with `""` as the key … |
| [fn:in-scope-prefixes](/reference/fn/in-scope-prefixes) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the prefixes of every namespace binding in force on an element, as strings: `""` stands for the default … |
| [fn:lang](/reference/fn/lang) | <span class="ref-badge ref-complete">Complete</span> | yes | Tests whether a node's language, given by the nearest `xml:lang` attribute on it or an ancestor, is the language you … |
| [fn:local-name](/reference/fn/local-name) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a node's name without its prefix, as a string: `item` for `ex:item`. Nodes without a name, and the empty … |
| [fn:name](/reference/fn/name) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a node's name as written, prefix included, as a string: `ex:item`. Nodes without a name, and the empty … |
| [fn:namespace-uri](/reference/fn/namespace-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the namespace URI of an element's or attribute's name, as an `xs:anyURI`; a name in no namespace, an unnamed … |
| [fn:namespace-uri-for-prefix](/reference/fn/namespace-uri-for-prefix) | <span class="ref-badge ref-complete">Complete</span> | yes | Looks a prefix up among the namespaces in scope on an element and returns the URI it is bound to, or the empty … |
| [fn:path](/reference/fn/path) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns an XPath expression, as a string, that selects a node from the root of its tree: `/Q{}order[1]/Q{}item[2]`. … |
| [fn:root](/reference/fn/root) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the top of the tree a node belongs to: the document node for a parsed document, the outermost element for a … |
| [fn:siblings](/reference/fn/siblings) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a node together with all its siblings, that is every child of its parent, in document order. A node without … |
| [fn:distinct-ordered-nodes](/reference/fn/distinct-ordered-nodes) | <span class="ref-badge ref-complete">Complete</span> | yes | Removes repeated nodes from a sequence (by identity, not by value) and puts the rest in document order: what a path … |
| [fn:innermost](/reference/fn/innermost) | <span class="ref-badge ref-complete">Complete</span> | yes | Keeps the nodes of a sequence that contain no other node of the sequence, in document order without duplicates: of a … |
| [fn:outermost](/reference/fn/outermost) | <span class="ref-badge ref-complete">Complete</span> | yes | Keeps the nodes of a sequence that are not inside another node of the sequence, in document order without … |
| [fn:id](/reference/fn/id) | <span class="ref-badge ref-complete">Complete</span> | yes | Finds the elements of a document whose ID matches one of the given strings, each of which may hold several … |
| [fn:element-with-id](/reference/fn/element-with-id) | <span class="ref-badge ref-complete">Complete</span> | yes | Finds the elements of a document identified by the given IDs, like `id`, except where a schema types a child element … |
| [fn:idref](/reference/fn/idref) | <span class="ref-badge ref-complete">Complete</span> | yes | Finds the attributes and elements of a document that refer to the given IDs: those typed `IDREF` or `IDREFS` (by the … |
| [fn:generate-id](/reference/fn/generate-id) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a short string that identifies a node: the same node always gives the same string within one run, different … |
| [fn:update](/reference/fn/update) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns an updated copy of an XML tree or JNode, map or array. A selector chooses attributes and descendants of the … |
| [fn:function-lookup](/reference/fn/function-lookup) | <span class="ref-badge ref-complete">Complete</span> | yes | Finds a function by its name and arity at run time and returns it as a function item, or the empty sequence when … |
| [fn:function-name](/reference/fn/function-name) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the name of a function item as an `xs:QName`, or the empty sequence for an anonymous function, a partial … |
| [fn:function-arity](/reference/fn/function-arity) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns how many arguments a function item takes. A map or an array is a function of one argument, its key or index. |
| [fn:function-annotations](/reference/fn/function-annotations) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the annotations of a function item, such as `%private` or an application's own `%local:deprecated("0.1")`, … |
| [map:build](/reference/map/build) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a map from a sequence by computing a key (and optionally a value) for each item. Items whose keys are equal … |
| [map:contains](/reference/map/contains) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a map has an entry for a key, whatever its value, even when the value is the empty sequence. |
| [map:empty](/reference/map/empty) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a map has no entries. |
| [map:entries](/reference/map/entries) | <span class="ref-badge ref-complete">Complete</span> | yes | Splits a map into a sequence of single-entry maps, one per entry, in the map's order. |
| [map:entry](/reference/map/entry) | <span class="ref-badge ref-complete">Complete</span> | yes | Makes a map with exactly one entry, from a key and a value. |
| [map:filter](/reference/map/filter) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a map with only the entries for which a predicate, called with each key and value, returns true. The order … |
| [map:find](/reference/map/find) | <span class="ref-badge ref-complete">Complete</span> | yes | Searches maps and arrays at any depth for entries with a given key and returns all their values as one array, depth … |
| [map:for-each](/reference/map/for-each) | <span class="ref-badge ref-complete">Complete</span> | yes | Calls a function with each key and value of a map, in the map's order, and returns the concatenated results as a … |
| [map:get](/reference/map/get) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the value stored under a key, or the empty sequence (or a default you give) when the map has no such key. |
| [map:items](/reference/map/items) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the values of all entries of a map, in the map's order, concatenated into one sequence. |
| [map:keys](/reference/map/keys) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the keys of a map as a sequence of atomic values, in the map's order. |
| [map:merge](/reference/map/merge) | <span class="ref-badge ref-complete">Complete</span> | yes | Combines a sequence of maps into one. When two maps share a key, the `duplicates` option decides what happens; by … |
| [map:put](/reference/map/put) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a copy of a map with one key set to a new value: added when the key is new, replaced when it exists. The … |
| [map:remove](/reference/map/remove) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a copy of a map without the entries for the given keys. Keys the map does not have are ignored. |
| [map:size](/reference/map/size) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the number of entries in a map. |
| [fn:element-to-map-plan](/reference/fn/element-to-map-plan) | <span class="ref-badge ref-complete">Complete</span> | yes | Looks at sample documents or elements and returns a conversion plan for `fn:element-to-map`: for each element name … |
| [fn:element-to-map](/reference/fn/element-to-map) | <span class="ref-badge ref-complete">Complete</span> | yes | Converts an element and everything below it into a map shaped for JSON output: the element's name is the one key, … |
| [fn:map-to-element](/reference/fn/map-to-element) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds an element from a single-entry map in the shape `fn:element-to-map` produces: the key is the element name, … |
| [array:append](/reference/array/append) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a copy of an array with one new member added at the end. The new member may be any sequence, including the … |
| [array:build](/reference/array/build) | <span class="ref-badge ref-complete">Complete</span> | yes | Makes an array with one member per input item, each member the result of a function applied to the item (by default … |
| [array:empty](/reference/array/empty) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether an array has no members. |
| [array:filter](/reference/array/filter) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns an array of the members for which a predicate returns true, in their original order. |
| [array:flatten](/reference/array/flatten) | <span class="ref-badge ref-complete">Complete</span> | yes | Replaces every array in a sequence by its members, at any depth, and returns the resulting flat sequence of items. |
| [array:fold-left](/reference/array/fold-left) | <span class="ref-badge ref-complete">Complete</span> | yes | Walks an array from the first member to the last, calling a function with the result so far and the next member, and … |
| [array:fold-right](/reference/array/fold-right) | <span class="ref-badge ref-complete">Complete</span> | yes | Walks an array from the last member to the first, calling a function with each member and the result so far, and … |
| [array:foot](/reference/array/foot) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the last member of an array, which may be a sequence. |
| [array:for-each](/reference/array/for-each) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a new array of the same size, each member replaced by the result of a function applied to it. |
| [array:for-each-pair](/reference/array/for-each-pair) | <span class="ref-badge ref-complete">Complete</span> | yes | Walks two arrays side by side and returns an array of the results of a function called with each pair of members. … |
| [array:get](/reference/array/get) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the member at a position, counting from 1. A position outside the array is an error, unless a third argument … |
| [array:head](/reference/array/head) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the first member of an array, which may be a sequence. |
| [array:index-of](/reference/array/index-of) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the positions of the members that are deep-equal to a target value, in ascending order. |
| [array:index-where](/reference/array/index-where) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the positions of the members for which a predicate returns true, in ascending order. |
| [array:insert-before](/reference/array/insert-before) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a copy of an array with a new member inserted at a position; the members from that position on move one … |
| [array:items](/reference/array/items) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the members of an array concatenated into one sequence; the boundaries between members are lost. |
| [array:join](/reference/array/join) | <span class="ref-badge ref-complete">Complete</span> | yes | Concatenates a sequence of arrays into one array whose members are all their members, in order. |
| [array:members](/reference/array/members) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the members of an array as a sequence of JNodes, one per member: `jvalue()` gives the member's value, a … |
| [array:of-members](/reference/array/of-members) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds an array from a sequence of JNodes, one member per JNode, each member the JNode's value. The inverse of … |
| [array:put](/reference/array/put) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a copy of an array with the member at one position replaced by a new value. The array keeps its size. |
| [array:remove](/reference/array/remove) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a copy of an array without the members at the given positions; the other members keep their order. |
| [array:reverse](/reference/array/reverse) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns an array with the same members in reverse order. Each member keeps its own items in their order. |
| [array:size](/reference/array/size) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the number of members in an array. A member that is a sequence, even an empty one, counts once. |
| [array:slice](/reference/array/slice) | <span class="ref-badge ref-complete">Complete</span> | yes | Selects members by start, end and step, like Python's slices: negative positions count from the end, a negative step … |
| [array:sort](/reference/array/sort) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the members of an array in ascending order of a sort key, by default the member's atomized value, optionally … |
| [array:sort-by](/reference/array/sort-by) | <span class="ref-badge ref-complete">Complete</span> | yes | Sorts the members of an array by one or more sort keys, each a record with a `key` function, an `order` (`ascending` … |
| [array:sort-with](/reference/array/sort-with) | <span class="ref-badge ref-complete">Complete</span> | yes | Sorts the members of an array with comparator functions: each returns a negative integer, zero or a positive integer … |
| [array:split](/reference/array/split) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns an array into a sequence of single-member arrays, one for each member, so members that are sequences stay apart. |
| [array:subarray](/reference/array/subarray) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the members from a start position, either to the end or for a given number of members. A range that runs … |
| [array:tail](/reference/array/tail) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns an array of all members but the first. |
| [array:trunk](/reference/array/trunk) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns an array of all members but the last. |
| [fn:jtree](/reference/fn/jtree) | <span class="ref-badge ref-complete">Complete</span> | yes | Wraps a value, usually a map or an array such as parsed JSON, in a root JNode, so that path expressions can walk it: … |
| [fn:jkey](/reference/fn/jkey) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the key under which a JNode sits in its parent: the map key for an entry of a map, the 1-based position for … |
| [fn:jvalue](/reference/fn/jvalue) | <span class="ref-badge ref-complete">Complete</span> | yes | Unwraps a JNode, returning the map entry's value or array member it stands for. An ordinary item passes through … |
| [fn:doc](/reference/fn/doc) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads and parses the XML document at a URI and returns its document node. A relative URI is resolved against the … |
| [fn:doc-available](/reference/fn/doc-available) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether `doc` would succeed for a URI: `true` when the resource can be read and parses as a well-formed XML … |
| [fn:collection](/reference/fn/collection) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the items of a collection named by a URI. In the CLI a collection names a local directory. By default it … |
| [fn:uri-collection](/reference/fn/uri-collection) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the URIs of a collection's resources without reading them. For sxml the URI names a directory, and the … |
| [fn:unparsed-text](/reference/fn/unparsed-text) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a text resource at a URI and returns its whole content as one string, decoded from UTF-8 (or UTF-16, when a … |
| [fn:unparsed-text-lines](/reference/fn/unparsed-text-lines) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a text resource like `unparsed-text` and returns it as a sequence of lines, one string per line, without the … |
| [fn:unparsed-text-available](/reference/fn/unparsed-text-available) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether `unparsed-text` would succeed for a URI and encoding: `true` when the resource can be read and decodes … |
| [fn:unparsed-binary](/reference/fn/unparsed-binary) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a resource at a URI and returns its bytes, unchanged, as one `xs:base64Binary` item. |
| [fn:system-properties](/reference/fn/system-properties) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a map describing the processor: the XPath and XSD versions it implements, its name and version, and which … |
| [fn:environment-variable](/reference/fn/environment-variable) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the value of an environment variable of the evaluation, or the empty sequence when there is no variable of … |
| [fn:available-environment-variables](/reference/fn/available-environment-variables) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the names of the environment variables the evaluation can read with `environment-variable`, in no particular … |
| [fn:parse-xml](/reference/fn/parse-xml) | <span class="ref-badge ref-complete">Complete</span> | yes | Parses a string (or bytes) holding a complete XML document and returns a new document node, which you can navigate … |
| [fn:parse-xml-fragment](/reference/fn/parse-xml-fragment) | <span class="ref-badge ref-complete">Complete</span> | yes | Parses a string of XML content that need not be a whole document: any number of elements, text in between, or no … |
| [fn:serialize](/reference/fn/serialize) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns a value into a string, the way a query's output would be written: XML markup by default, or JSON, HTML, text, … |
| [fn:xsd-validator](/reference/fn/xsd-validator) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a validation function from an XSD schema. Calling that function on a document, element or attribute returns a … |
| [fn:parse-html](/reference/fn/parse-html) | <span class="ref-badge ref-complete">Complete</span> | yes | Parses HTML the way a web browser does, repairing unclosed and misnested tags, and returns a document node whose … |
| [fn:html-doc](/reference/fn/html-doc) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads an HTML file at a URI and parses it as a browser would, returning a document node with elements in the XHTML … |
| [fn:parse-json](/reference/fn/parse-json) | <span class="ref-badge ref-complete">Complete</span> | yes | Parses a JSON text into XDM values: objects become maps, arrays become arrays, strings `xs:string`, numbers … |
| [fn:json-doc](/reference/fn/json-doc) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a JSON file at a URI and parses it as `parse-json` does, returning maps, arrays and atomic values. |
| [fn:json-to-xml](/reference/fn/json-to-xml) | <span class="ref-badge ref-complete">Complete</span> | yes | Parses a JSON text into XML: one element per JSON value (`map`, `array`, `string`, `number`, `boolean`, `null`) in … |
| [fn:xml-to-json](/reference/fn/xml-to-json) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes the XML representation of JSON (the `fn:map`, `fn:array`, `fn:string`, `fn:number`, `fn:boolean` and … |
| [fn:parse-csv](/reference/fn/parse-csv) | <span class="ref-badge ref-complete">Complete</span> | yes | Parses CSV text into a record: `rows` holds one array of strings per row and `get(row, column)` reads one field; … |
| [fn:csv-doc](/reference/fn/csv-doc) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a CSV file at a URI and parses it as `parse-csv` does, returning the record with its `rows` and, with a … |
| [fn:csv-to-xml](/reference/fn/csv-to-xml) | <span class="ref-badge ref-complete">Complete</span> | yes | Parses CSV text into XML: a `csv` element with a `row` per row and a `field` per field, all in the `fn` namespace; … |
| [fn:invisible-xml](/reference/fn/invisible-xml) | <span class="ref-badge ref-complete">Complete</span> | yes | Compiles an Invisible XML grammar into a parser function. Calling the function on a string parses it by the grammar … |
| [fn:load-xquery-module](/reference/fn/load-xquery-module) | <span class="ref-badge ref-complete">Complete</span> | yes | Compiles an XQuery library module at run time, from a string or a file, and returns its public functions and global … |
| [fn:transform](/reference/fn/transform) | <span class="ref-badge ref-complete">Complete</span> | yes | Runs an XSLT stylesheet from inside XPath or XQuery and returns its results as a map: the principal result under the … |
| [fn:op](/reference/fn/op) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns the name of a binary operator, such as `"+"`, `"&#124;&#124;"` or `"union"`, into a function of two arguments that … |
| [fn:schema-type](/reference/fn/schema-type) | <span class="ref-badge ref-complete">Complete</span> | yes | Looks up a schema type by name, such as `#xs:integer`, and returns a record describing it: its name, variety, base … |
| [fn:type-of](/reference/fn/type-of) | <span class="ref-badge ref-complete">Complete</span> | yes | Describes the type of any value as a sequence-type string, such as `"xs:integer+"` or `"(xs:integer&#124;xs:decimal)+"`, … |
| [fn:atomic-type-annotation](/reference/fn/atomic-type-annotation) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the schema type of one atomic value as a type record (the same record `schema-type` gives), from which … |
| [fn:node-type-annotation](/reference/fn/node-type-annotation) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the type annotation of an element or attribute as a type record: `xs:untyped` and `xs:untypedAtomic` for … |
| [fn:current-date](/reference/fn/current-date) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns today's date, in the implicit timezone, as an `xs:date` with that timezone: the date part of … |
| [fn:current-dateTime](/reference/fn/current-dateTime) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the moment the evaluation started, as an `xs:dateTimeStamp` in the implicit timezone. Every call within one … |
| [fn:current-time](/reference/fn/current-time) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the time of day at which the evaluation started, in the implicit timezone, as an `xs:time`: the time part of … |
| [fn:default-collation](/reference/fn/default-collation) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the URI of the collation that string comparisons, sorting and functions such as `compare` and … |
| [fn:default-language](/reference/fn/default-language) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the language of the evaluation, an `xs:language` such as `"en"`, which `format-date`, `format-integer` and … |
| [fn:implicit-timezone](/reference/fn/implicit-timezone) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the implicit timezone of the evaluation as an `xs:dayTimeDuration`: the offset that dates and times without … |
| [fn:last](/reference/fn/last) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the number of items in the sequence being processed: the context size inside a predicate, after `!`, or in … |
| [fn:position](/reference/fn/position) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the position, counted from 1, of the context item in the sequence being processed: inside a predicate, after … |
| [fn:static-base-uri](/reference/fn/static-base-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the base URI of the query or stylesheet itself, against which relative URIs in `doc`, `resolve-uri` and … |
| [fn:error](/reference/fn/error) | <span class="ref-badge ref-complete">Complete</span> | yes | Raises a dynamic error on purpose, with an error code (a QName), a description, and any value you want to hand to … |
| [fn:trace](/reference/fn/trace) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns its input unchanged and, as a side effect, writes it to a diagnostic output with an optional label. sxml … |
| [fn:message](/reference/fn/message) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes a value, with an optional label, to a diagnostic output and returns the empty sequence. sxml writes the value … |

### XSLT 4.0

| Function | Status | Documented | Summary |
|---|---|---|---|
| [fn:apply-templates](/reference/fn/apply-templates) | <span class="ref-badge ref-complete">Complete</span> | yes | Applies the stylesheet's template rules to items from inside an XPath expression and returns what they produce, as … |
| [fn:current-group](/reference/fn/current-group) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the items of the group that `xsl:for-each-group` is processing, in their original order. XSLT only. |
| [fn:current-grouping-key](/reference/fn/current-grouping-key) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the key shared by the items of the group that `xsl:for-each-group` is processing, when it groups with … |
| [fn:current-merge-group](/reference/fn/current-merge-group) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the items that share the current merge key inside an `xsl:merge-action`: all of them, or with a source name … |
| [fn:current-merge-key-array](/reference/fn/current-merge-key-array) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the merge key of the group an `xsl:merge-action` is processing as an array, one member per `xsl:merge-key`, … |
| [fn:current-merge-key](/reference/fn/current-merge-key) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the merge key of the group an `xsl:merge-action` is processing, as a flat sequence of atomic items: one per … |
| [fn:regex-groups](/reference/fn/regex-groups) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the captured groups of the current match in an `xsl:matching-substring` as a map: keys are group numbers, or … |
| [fn:regex-group](/reference/fn/regex-group) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the text a capturing group matched, inside the `xsl:matching-substring` of an `xsl:analyze-string`: … |
| [fn:stream-available](/reference/fn/stream-available) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a document at a URI can be read with `xsl:source-document streamable="yes"`: it exists and is … |
| [fn:accumulator-before](/reference/fn/accumulator-before) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the value an `xsl:accumulator` has when the document traversal reaches the context node, before its … |
| [fn:accumulator-after](/reference/fn/accumulator-after) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the value an `xsl:accumulator` has when the document traversal leaves the context node, after all its … |
| [fn:document](/reference/fn/document) | <span class="ref-badge ref-complete">Complete</span> | yes | XSLT's way to read other XML documents: takes one or more URIs (or nodes holding them) and returns their document … |
| [fn:key](/reference/fn/key) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the nodes an `xsl:key` declaration indexes under one or more values, in document order. XSLT only. |
| [fn:map-for-key](/reference/fn/map-for-key) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the whole index of an `xsl:key` as a map, from each key value to the nodes indexed under it, for a document … |
| [fn:copy-of](/reference/fn/copy-of) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a deep copy of each item of its argument, or of the context item: nodes become new, parentless trees, other … |
| [fn:snapshot](/reference/fn/snapshot) | <span class="ref-badge ref-complete">Complete</span> | yes | Copies each node of its argument (or the context item) together with copies of its ancestors and their attributes, … |
| [fn:current](/reference/fn/current) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the item that was the context item when the XPath expression began, before predicates and path steps changed … |
| [fn:unparsed-entity-uri](/reference/fn/unparsed-entity-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the absolute URI (the system identifier, resolved against the document's base URI) of an unparsed entity … |
| [fn:unparsed-entity-public-id](/reference/fn/unparsed-entity-public-id) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the public identifier of an unparsed entity declared in the DTD of the context node's document, or the empty … |
| [fn:system-property](/reference/fn/system-property) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns one property of the XSLT processor as a string, by a name in the XSLT namespace such as `xsl:version` or … |
| [fn:available-system-properties](/reference/fn/available-system-properties) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the names of the system properties the XSLT processor knows, as `xs:QName` values, so that each can be read … |
| [fn:function-available](/reference/fn/function-available) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a function of a given name, and optionally a given arity, can be called: a built-in function, a … |
| [fn:type-available](/reference/fn/type-available) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a schema type of a given name is known to the stylesheet: a built-in type such as `xs:integer` or one … |
| [fn:element-available](/reference/fn/element-available) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether the processor implements an XSLT element, such as `xsl:for-each-group`, or an extension instruction of … |
| [fn:character-map](/reference/fn/character-map) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the mappings of an `xsl:character-map` declared in the stylesheet as a map from each character to its … |
| [fn:current-output-uri](/reference/fn/current-output-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the absolute URI of the result the stylesheet is writing at this point: the principal output's, or inside … |

### EXPath Binary 4.0

| Function | Status | Documented | Summary |
|---|---|---|---|
| [bin:hex](/reference/bin/hex) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a binary value from hexadecimal digits, ignoring whitespace and underscores and adding a leading zero when … |
| [bin:bin](/reference/bin/bin) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a binary value from a string of 0 and 1 digits, ignoring whitespace and underscores and padding on the left … |
| [bin:octal](/reference/bin/octal) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a binary value from a string of octal digits: each digit becomes three bits, up to two leading zero bits are … |
| [bin:to-octets](/reference/bin/to-octets) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the octets of a binary value as a sequence of integers from 0 to 255, in order. |
| [bin:from-octets](/reference/bin/from-octets) | <span class="ref-badge ref-complete">Complete</span> | yes | Builds a binary value from a sequence of integers, each one an octet from 0 to 255. |
| [bin:to-base64url](/reference/bin/to-base64url) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a binary value as Base64url text: Base64 with `-` and `_` in place of `+` and `/`, and with no `=` padding. |
| [bin:from-base64url](/reference/bin/from-base64url) | <span class="ref-badge ref-complete">Complete</span> | yes | Decodes Base64url text into a binary value. Padding is optional and whitespace is ignored. |
| [bin:length](/reference/bin/length) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the number of octets in a binary value. |
| [bin:part](/reference/bin/part) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the octets of a binary value from a zero-based offset, either a given number of them or all the rest. |
| [bin:join](/reference/bin/join) | <span class="ref-badge ref-complete">Complete</span> | yes | Concatenates a sequence of binary values, in order, into one. |
| [bin:insert-before](/reference/bin/insert-before) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a binary value with extra octets inserted at a zero-based offset; the octets from the offset on move up. |
| [bin:pad-left](/reference/bin/pad-left) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a binary value with a number of copies of an octet, zero by default, added in front. |
| [bin:pad-right](/reference/bin/pad-right) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a binary value with a number of copies of an octet, zero by default, added at the end. |
| [bin:find](/reference/bin/find) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the zero-based offset of the first occurrence of a binary pattern at or after a given offset, or the empty … |
| [bin:infer-encoding](/reference/bin/infer-encoding) | <span class="ref-badge ref-complete">Complete</span> | yes | Looks at the start of encoded text for a byte order mark and returns a record of the encoding to decode it with and … |
| [bin:decode-string](/reference/bin/decode-string) | <span class="ref-badge ref-complete">Complete</span> | yes | Decodes binary data as text in a given encoding, UTF-8 by default, optionally only a range of it. A byte order mark … |
| [bin:encode-string](/reference/bin/encode-string) | <span class="ref-badge ref-complete">Complete</span> | yes | Encodes a string into binary data in a given encoding, UTF-8 by default, without adding a byte order mark. |
| [bin:pack-double](/reference/bin/pack-double) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes an `xs:double` as its 8-octet IEEE 754 binary form, big-endian unless you ask for little-endian. |
| [bin:pack-float](/reference/bin/pack-float) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes an `xs:float` as its 4-octet IEEE 754 binary form, big-endian unless you ask for little-endian. |
| [bin:pack-integer](/reference/bin/pack-integer) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes an integer as a two's-complement binary value of a given number of octets, big-endian unless you ask for … |
| [bin:unpack-double](/reference/bin/unpack-double) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads an `xs:double` from the 8 octets at a zero-based offset, in IEEE 754 form, big-endian unless you ask for … |
| [bin:unpack-float](/reference/bin/unpack-float) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads an `xs:float` from the 4 octets at a zero-based offset, in IEEE 754 form, big-endian unless you ask for … |
| [bin:unpack-integer](/reference/bin/unpack-integer) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a signed two's-complement integer from a given number of octets at a zero-based offset, big-endian unless you … |
| [bin:unpack-unsigned-integer](/reference/bin/unpack-unsigned-integer) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads an unsigned integer from a given number of octets at a zero-based offset, big-endian unless you ask for … |
| [bin:or](/reference/bin/or) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the bitwise OR of two binary values of the same length: a bit is set in the result when it is set in either … |
| [bin:xor](/reference/bin/xor) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the bitwise exclusive OR of two binary values of the same length: a bit is set in the result when the … |
| [bin:and](/reference/bin/and) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the bitwise AND of two binary values of the same length: a bit is set in the result only when it is set in … |
| [bin:not](/reference/bin/not) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a binary value of the same length with every bit inverted. |
| [bin:shift](/reference/bin/shift) | <span class="ref-badge ref-complete">Complete</span> | yes | Shifts all the bits of a binary value left (positive `$by`) or right (negative `$by`), filling with zero bits and … |
| [bin:rotate](/reference/bin/rotate) | <span class="ref-badge ref-complete">Complete</span> | yes | Rotates the bits of a binary value left (positive `$by`) or right (negative `$by`): bits that leave one end come … |
| [bin:is-bit-set](/reference/bin/is-bit-set) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether the bit at a zero-based position is 1. Position 0 is the most significant bit of the first octet. |
| [bin:set-bits](/reference/bin/set-bits) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a binary value with the bits at the given zero-based positions set to 1, or cleared to 0 when `$set` is … |
| [bin:count-bits-set](/reference/bin/count-bits-set) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns how many bits of a binary value are 1, also known as the population count. |

### EXPath File 4.0

| Function | Status | Documented | Summary |
|---|---|---|---|
| [file:name](/reference/file/name) | <span class="ref-badge ref-complete">Complete</span> | yes | Gives the last segment of a path, the name of the file or directory it points to, by looking at the text alone: … |
| [file:last-modified](/reference/file/last-modified) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns when a file or directory was last changed, as an `xs:dateTime` with a timezone, so it compares directly with … |
| [file:size](/reference/file/size) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the size of a file in bytes. For a directory it returns 0, or with `$recursive` set to `true()` the total … |
| [file:exists](/reference/file/exists) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether anything, a file or a directory, is at a path. It never raises an error: a path that cannot be checked … |
| [file:is-dir](/reference/file/is-dir) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a path names an existing directory. A file, a missing path or one that cannot be checked gives … |
| [file:is-file](/reference/file/is-file) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a path names an existing regular file. A directory, a missing path or one that cannot be checked gives … |
| [file:is-absolute](/reference/file/is-absolute) | <span class="ref-badge ref-complete">Complete</span> | yes | Tells whether a path is absolute, that is, names a location without reference to the current directory. It looks at … |
| [file:copy](/reference/file/copy) | <span class="ref-badge ref-complete">Complete</span> | yes | Copies a file, or a directory with everything in it, to a target path. An existing target file is overwritten; an … |
| [file:create-dir](/reference/file/create-dir) | <span class="ref-badge ref-complete">Complete</span> | yes | Creates a directory together with any missing parent directories. A directory that already exists is left as it is. |
| [file:create-temp-dir](/reference/file/create-temp-dir) | <span class="ref-badge ref-complete">Complete</span> | yes | Creates a new, empty directory with a unique name and returns its absolute path, ending with a separator. The name … |
| [file:create-temp-file](/reference/file/create-temp-file) | <span class="ref-badge ref-complete">Complete</span> | yes | Creates a new, empty file with a unique name and returns its absolute path. The name starts with `$prefix` and ends … |
| [file:delete](/reference/file/delete) | <span class="ref-badge ref-complete">Complete</span> | yes | Deletes a file or an empty directory; with `$recursive` set to `true()`, a directory and everything in it. A path … |
| [file:move](/reference/file/move) | <span class="ref-badge ref-complete">Complete</span> | yes | Moves or renames a file or a directory. An existing target file is overwritten; an existing target directory … |
| [file:append](/reference/file/append) | <span class="ref-badge ref-complete">Complete</span> | yes | Serializes a value, as `fn:serialize` would, and adds the result to the end of a file, creating the file if it is … |
| [file:append-binary](/reference/file/append-binary) | <span class="ref-badge ref-complete">Complete</span> | yes | Adds bytes to the end of a file, creating the file if it is missing. |
| [file:append-text](/reference/file/append-text) | <span class="ref-badge ref-complete">Complete</span> | yes | Adds a string to the end of a file exactly as it is, creating the file if it is missing. The string is encoded in … |
| [file:append-text-lines](/reference/file/append-text-lines) | <span class="ref-badge ref-complete">Complete</span> | yes | Adds strings to the end of a file, each followed by the operating system's line separator, creating the file if it … |
| [file:read-binary](/reference/file/read-binary) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a file's bytes as an `xs:base64Binary`, all of them or a range given by a 0-based offset and a length. |
| [file:read-text](/reference/file/read-text) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a whole file as one string. It decodes UTF-8 unless the file starts with a byte order mark or you name an … |
| [file:read-text-lines](/reference/file/read-text-lines) | <span class="ref-badge ref-complete">Complete</span> | yes | Reads a file as a sequence of strings, one per line, without the line ends. LF, CR and CRLF all end a line, and a … |
| [file:write](/reference/file/write) | <span class="ref-badge ref-complete">Complete</span> | yes | Serializes a value, as `fn:serialize` would, and writes the result to a file, replacing what was there. The options … |
| [file:write-binary](/reference/file/write-binary) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes bytes to a file. Without `$offset` it replaces the file; with one it overwrites the bytes from that 0-based … |
| [file:write-text](/reference/file/write-text) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes a string to a file exactly as it is, in UTF-8 or the encoding you name, replacing what was there. Nothing is … |
| [file:write-text-lines](/reference/file/write-text-lines) | <span class="ref-badge ref-complete">Complete</span> | yes | Writes a sequence of strings to a file, one per line, each followed by the operating system's line separator, … |
| [file:parent](/reference/file/parent) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the absolute path of the directory that contains a path, ending with a separator, or the empty sequence for … |
| [file:children](/reference/file/children) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the paths of the files and directories directly inside a directory, each made of the directory path and the … |
| [file:descendants](/reference/file/descendants) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the paths of every file and directory below a directory, at any depth. Options limit the depth, filter the … |
| [file:list](/reference/file/list) | <span class="ref-badge ref-complete">Complete</span> | yes | Lists the entries of a directory as paths relative to it, optionally the whole tree below it, and optionally only … |
| [file:list-roots](/reference/file/list-roots) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the root directories of the file system: a single `/` on Linux and macOS, the drive roots such as `C:\` on … |
| [file:resolve-path](/reference/file/resolve-path) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns a path into a normalized absolute one: a relative path is resolved against `$base` or the current directory, … |
| [file:path-to-native](/reference/file/path-to-native) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the canonical path of an existing file or directory: absolute, in the operating system's form, with `.`, … |
| [file:path-to-uri](/reference/file/path-to-uri) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns a file system path into a `file:` URI, as an `xs:anyURI`. A relative path is resolved against the current … |
| [file:dir-separator](/reference/file/dir-separator) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the character that separates the segments of a path on this operating system: `/` on Linux and macOS, `\` on … |
| [file:line-separator](/reference/file/line-separator) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the line end of this operating system: a newline (`&#10;`) on Linux and macOS, a carriage return and newline … |
| [file:path-separator](/reference/file/path-separator) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the character that separates the entries of a list of paths, as in the `PATH` environment variable: `:` on … |
| [file:temp-dir](/reference/file/temp-dir) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the absolute path of the operating system's directory for temporary files, ending with a separator, such as … |
| [file:base-dir](/reference/file/base-dir) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the directory of the query's static base URI as an absolute path, ending with a separator, or the empty … |
| [file:current-dir](/reference/file/current-dir) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the absolute path of the current working directory, ending with a separator. Every relative path given to a … |

### sxml extensions

| Function | Status | Documented | Summary |
|---|---|---|---|
| [exsl:node-set](/reference/exsl/node-set) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns a variable's value into nodes an XSLT 1.0 stylesheet can navigate. sxml has no result tree fragments, so it … |
| [exsl:object-type](/reference/exsl/object-type) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the XPath 1.0 type of a value as a string: `"string"`, `"number"`, `"boolean"`, `"node-set"`, or … |
| [tree-sitter:languages](/reference/tree-sitter/languages) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the names of the programming languages `tree-sitter:parse` can read, sorted and each once: the grammars … |
| [tree-sitter:parse](/reference/tree-sitter/parse) | <span class="ref-badge ref-complete">Complete</span> | yes | Parses program source code with a tree-sitter grammar and returns its syntax tree as an XML document: one element … |
| [exi:parse](/reference/exi/parse) | <span class="ref-badge ref-complete">Complete</span> | yes | Decodes an EXI stream, the W3C's compact binary form of XML, into a document node. |
| [exi:serialize](/reference/exi/serialize) | <span class="ref-badge ref-complete">Complete</span> | yes | Encodes a document or element as an EXI stream, the W3C's compact binary form of XML, and returns its octets as an … |
| [graph:dominates](/reference/graph/dominates) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns true if vertex `$a` dominates vertex `$b` according to an immediate-dominator map or a `graph:dominators` … |
| [graph:dominators](/reference/graph/dominators) | <span class="ref-badge ref-complete">Complete</span> | yes | Computes Lengauer-Tarjan immediate dominators, the dominator tree, dominance frontiers, and reverse postorder from … |
| [graph:fixpoint](/reference/graph/fixpoint) | <span class="ref-badge ref-complete">Complete</span> | yes | Runs a priority-worklist iterative fixpoint over a directed graph until every vertex value stabilizes, returning the … |
| [graph:reachable](/reference/graph/reachable) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns every vertex reachable from one or more root vertices in a directed adjacency map, in deterministic … |
| [graph:scc](/reference/graph/scc) | <span class="ref-badge ref-complete">Complete</span> | yes | Partitions a directed graph into strongly connected components, returned as a sequence of non-empty arrays in … |
| [graph:shortest-path](/reference/graph/shortest-path) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns a shortest unweighted vertex path from any start vertex in `$from` to any target vertex in `$to`, or the … |
| [graph:topological-sort](/reference/graph/topological-sort) | <span class="ref-badge ref-complete">Complete</span> | yes | Orders the vertices of an acyclic directed graph so that `u` precedes `v` for every edge `u -> v`, raising … |
| [graph:transpose](/reference/graph/transpose) | <span class="ref-badge ref-complete">Complete</span> | yes | Reverses every directed edge in an adjacency map, returning a map whose keys include every source and sink vertex. |
| [lex:compile](/reference/lex/compile) | <span class="ref-badge ref-complete">Complete</span> | yes | Compiles declarative multi-mode regular expression rules into a byte-equivalence-class DFA lexer record with … |
| [lex:next](/reference/lex/next) | <span class="ref-badge ref-complete">Complete</span> | yes | Matches a single non-skipped token at a 1-based codepoint offset using a compiled lexer from `lex:compile`, … |
| [lex:scan-until](/reference/lex/scan-until) | <span class="ref-badge ref-complete">Complete</span> | yes | Advances a compiled lexer at native speed, coalescing non-trigger tokens into a single passthrough string until a … |
| [lex:tokenize](/reference/lex/tokenize) | <span class="ref-badge ref-complete">Complete</span> | yes | Batch-tokenizes a string with a compiled lexer from `lex:compile`, supporting options for mode, starting offset, … |
