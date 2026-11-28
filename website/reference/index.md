---
title: Function reference
outline: [2, 2]
---

# Function reference

Every function sxml implements or that a specification it follows defines, one page each: the signature, a short summary for developers, examples whose output is what sxml prints, and the evidence that the implementation conforms.

This page is generated (`tools/reference/build.py`) from the specifications' function catalogs, the functions sxml registers and a run of the W3C QT4 test suite. The same data is machine-readable: [functions.xml](/reference/functions.xml) ([schema](/reference/functions.xsd)).

## Progress

In the table of contents, a dot's colour is the status: <span class="ref-dot ref-dot-complete"></span>complete, <span class="ref-dot ref-dot-partial"></span>partial, <span class="ref-dot ref-dot-missing"></span>not implemented; a hollow dot (<span class="ref-dot ref-dot-complete ref-dot-undocumented"></span>) is a function not documented yet.

- **Implemented:** <span class="ref-bar"><span style="width: 100%"></span></span> 406 / 408 (100 %)
- **Complete** (every QT4 test and specification example that runs passes, signature as specified): <span class="ref-bar"><span style="width: 91%"></span></span> 373 / 408 (91 %)
- **Documented:** <span class="ref-bar"><span style="width: 1%"></span></span> 3 / 408 (1 %)

| Group | Functions | Implemented | Complete | Partial | Not implemented | Documented |
|---|--:|--:|--:|--:|--:|--:|
| F&O 4.0 | 305 | 303 | 284 | 19 | 2 | 2 |
| XSLT 4.0 | 26 | 26 | 16 | 10 | 0 | 0 |
| EXPath Binary 4.0 | 33 | 33 | 32 | 1 | 0 | 0 |
| EXPath File 4.0 | 38 | 38 | 35 | 3 | 0 | 0 |
| sxml extensions | 6 | 6 | 6 | 0 | 0 | 1 |
| **All** | **408** | **406** | **373** | **33** | **2** | **3** |

QT4 evidence: XP40 at commit `bb13fa042652` of 2026-11-28; XQ40 at commit `bb13fa042652` of 2026-11-28; XT40 at commit `bb13fa042652` of 2026-11-28. Specifications: qt4cg/qtspecs at `87d8fcce665d`.

## History

| Date | Functions | Implemented | Complete | Documented |
|---|--:|--:|--:|--:|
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
| [fn:empty](/reference/fn/empty) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:exists](/reference/fn/exists) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:foot](/reference/fn/foot) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:head](/reference/fn/head) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:identity](/reference/fn/identity) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:insert-before](/reference/fn/insert-before) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:insert-separator](/reference/fn/insert-separator) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:items-at](/reference/fn/items-at) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:remove](/reference/fn/remove) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:replicate](/reference/fn/replicate) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:reverse](/reference/fn/reverse) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:slice](/reference/fn/slice) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:subsequence](/reference/fn/subsequence) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:tail](/reference/fn/tail) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:trunk](/reference/fn/trunk) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:unordered](/reference/fn/unordered) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:void](/reference/fn/void) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:atomic-equal](/reference/fn/atomic-equal) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:compare](/reference/fn/compare) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:contains-subsequence](/reference/fn/contains-subsequence) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:deep-equal](/reference/fn/deep-equal) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:distinct-values](/reference/fn/distinct-values) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:duplicate-values](/reference/fn/duplicate-values) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:ends-with-subsequence](/reference/fn/ends-with-subsequence) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:index-of](/reference/fn/index-of) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:starts-with-subsequence](/reference/fn/starts-with-subsequence) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:exactly-one](/reference/fn/exactly-one) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:one-or-more](/reference/fn/one-or-more) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:zero-or-one](/reference/fn/zero-or-one) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:count](/reference/fn/count) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:all-equal](/reference/fn/all-equal) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:all-different](/reference/fn/all-different) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:avg](/reference/fn/avg) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:max](/reference/fn/max) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:min](/reference/fn/min) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:sum](/reference/fn/sum) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:apply](/reference/fn/apply) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:do-until](/reference/fn/do-until) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:drop-while](/reference/fn/drop-while) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:every](/reference/fn/every) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:filter](/reference/fn/filter) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:fold-left](/reference/fn/fold-left) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:fold-right](/reference/fn/fold-right) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:for-each](/reference/fn/for-each) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:for-each-pair](/reference/fn/for-each-pair) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:generate](/reference/fn/generate) | <span class="ref-badge ref-missing">Not implemented</span> | — |  |
| [fn:highest](/reference/fn/highest) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:index-where](/reference/fn/index-where) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:lowest](/reference/fn/lowest) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:partial-apply](/reference/fn/partial-apply) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:partition](/reference/fn/partition) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:scan](/reference/fn/scan) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:some](/reference/fn/some) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:sort](/reference/fn/sort) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:sort-by](/reference/fn/sort-by) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:sort-with](/reference/fn/sort-with) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:take-while](/reference/fn/take-while) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:transitive-closure](/reference/fn/transitive-closure) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:while-do](/reference/fn/while-do) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:true](/reference/fn/true) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:false](/reference/fn/false) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:boolean](/reference/fn/boolean) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:not](/reference/fn/not) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:divide-decimals](/reference/fn/divide-decimals) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:abs](/reference/fn/abs) | <span class="ref-badge ref-complete">Complete</span> | yes | Returns the absolute value of a number, keeping its numeric type: an `xs:integer` stays an `xs:integer`, a … |
| [fn:ceiling](/reference/fn/ceiling) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:floor](/reference/fn/floor) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:round](/reference/fn/round) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:round-half-to-even](/reference/fn/round-half-to-even) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:is-NaN](/reference/fn/is-NaN) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:number](/reference/fn/number) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:parse-integer](/reference/fn/parse-integer) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:format-integer](/reference/fn/format-integer) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:format-number](/reference/fn/format-number) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [math:pi](/reference/math/pi) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:e](/reference/math/e) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:acos](/reference/math/acos) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:asin](/reference/math/asin) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:atan](/reference/math/atan) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:atan2](/reference/math/atan2) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:cos](/reference/math/cos) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:cosh](/reference/math/cosh) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:exp](/reference/math/exp) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:exp10](/reference/math/exp10) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:log](/reference/math/log) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:log10](/reference/math/log10) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:pow](/reference/math/pow) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:sin](/reference/math/sin) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:sinh](/reference/math/sinh) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:sqrt](/reference/math/sqrt) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:tan](/reference/math/tan) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [math:tanh](/reference/math/tanh) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:random-number-generator](/reference/fn/random-number-generator) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:codepoint-equal](/reference/fn/codepoint-equal) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:collation](/reference/fn/collation) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:collation-available](/reference/fn/collation-available) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:collation-key](/reference/fn/collation-key) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:contains-token](/reference/fn/contains-token) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:char](/reference/fn/char) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:characters](/reference/fn/characters) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:graphemes](/reference/fn/graphemes) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:codepoints-to-string](/reference/fn/codepoints-to-string) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:string-to-codepoints](/reference/fn/string-to-codepoints) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:concat](/reference/fn/concat) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:string-join](/reference/fn/string-join) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:pad-string](/reference/fn/pad-string) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:substring](/reference/fn/substring) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:index-of-substring](/reference/fn/index-of-substring) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:string-length](/reference/fn/string-length) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:normalize-space](/reference/fn/normalize-space) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:trim-space](/reference/fn/trim-space) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:normalize-unicode](/reference/fn/normalize-unicode) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:upper-case](/reference/fn/upper-case) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:lower-case](/reference/fn/lower-case) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:translate](/reference/fn/translate) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:hash](/reference/fn/hash) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:contains](/reference/fn/contains) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:starts-with](/reference/fn/starts-with) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:ends-with](/reference/fn/ends-with) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:substring-before](/reference/fn/substring-before) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:substring-after](/reference/fn/substring-after) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:substring-before-last](/reference/fn/substring-before-last) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:substring-after-last](/reference/fn/substring-after-last) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:matches](/reference/fn/matches) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:replace](/reference/fn/replace) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:tokenize](/reference/fn/tokenize) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:analyze-string](/reference/fn/analyze-string) | <span class="ref-badge ref-partial">Partial</span> | yes | Splits a string by a regular expression into an `fn:analyze-string-result` element whose `fn:match` and … |
| [fn:matching-segments](/reference/fn/matching-segments) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:regex](/reference/fn/regex) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:decode-from-uri](/reference/fn/decode-from-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:encode-for-uri](/reference/fn/encode-for-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:escape-html-uri](/reference/fn/escape-html-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:iri-to-uri](/reference/fn/iri-to-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:resolve-uri](/reference/fn/resolve-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:parse-uri](/reference/fn/parse-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:build-uri](/reference/fn/build-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:years-from-duration](/reference/fn/years-from-duration) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:months-from-duration](/reference/fn/months-from-duration) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:days-from-duration](/reference/fn/days-from-duration) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:hours-from-duration](/reference/fn/hours-from-duration) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:minutes-from-duration](/reference/fn/minutes-from-duration) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:seconds-from-duration](/reference/fn/seconds-from-duration) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:seconds](/reference/fn/seconds) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:duration-to-seconds](/reference/fn/duration-to-seconds) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:dateTime](/reference/fn/dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:build-dateTime](/reference/fn/build-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:unix-dateTime](/reference/fn/unix-dateTime) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:year-from-dateTime](/reference/fn/year-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:month-from-dateTime](/reference/fn/month-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:day-from-dateTime](/reference/fn/day-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:hours-from-dateTime](/reference/fn/hours-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:minutes-from-dateTime](/reference/fn/minutes-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:seconds-from-dateTime](/reference/fn/seconds-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:timezone-from-dateTime](/reference/fn/timezone-from-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:year-from-date](/reference/fn/year-from-date) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:month-from-date](/reference/fn/month-from-date) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:day-from-date](/reference/fn/day-from-date) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:days-in-month](/reference/fn/days-in-month) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:timezone-from-date](/reference/fn/timezone-from-date) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:hours-from-time](/reference/fn/hours-from-time) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:minutes-from-time](/reference/fn/minutes-from-time) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:seconds-from-time](/reference/fn/seconds-from-time) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:timezone-from-time](/reference/fn/timezone-from-time) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:parts-of-dateTime](/reference/fn/parts-of-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:adjust-date-to-timezone](/reference/fn/adjust-date-to-timezone) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:adjust-time-to-timezone](/reference/fn/adjust-time-to-timezone) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:civil-timezone](/reference/fn/civil-timezone) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:format-dateTime](/reference/fn/format-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:format-date](/reference/fn/format-date) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:format-time](/reference/fn/format-time) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:parse-ietf-date](/reference/fn/parse-ietf-date) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:QName](/reference/fn/QName) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:parse-QName](/reference/fn/parse-QName) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:resolve-QName](/reference/fn/resolve-QName) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:prefix-from-QName](/reference/fn/prefix-from-QName) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:local-name-from-QName](/reference/fn/local-name-from-QName) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:namespace-uri-from-QName](/reference/fn/namespace-uri-from-QName) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:expanded-QName](/reference/fn/expanded-QName) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:base-uri](/reference/fn/base-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:document-uri](/reference/fn/document-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:location](/reference/fn/location) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:nilled](/reference/fn/nilled) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:node-name](/reference/fn/node-name) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:string](/reference/fn/string) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:data](/reference/fn/data) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:has-children](/reference/fn/has-children) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:in-scope-namespaces](/reference/fn/in-scope-namespaces) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:in-scope-prefixes](/reference/fn/in-scope-prefixes) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:lang](/reference/fn/lang) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:local-name](/reference/fn/local-name) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:name](/reference/fn/name) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:namespace-uri](/reference/fn/namespace-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:namespace-uri-for-prefix](/reference/fn/namespace-uri-for-prefix) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:path](/reference/fn/path) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:root](/reference/fn/root) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:siblings](/reference/fn/siblings) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:distinct-ordered-nodes](/reference/fn/distinct-ordered-nodes) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:innermost](/reference/fn/innermost) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:outermost](/reference/fn/outermost) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:id](/reference/fn/id) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:element-with-id](/reference/fn/element-with-id) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:idref](/reference/fn/idref) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:generate-id](/reference/fn/generate-id) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:update](/reference/fn/update) | <span class="ref-badge ref-missing">Not implemented</span> | — |  |
| [fn:function-lookup](/reference/fn/function-lookup) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:function-name](/reference/fn/function-name) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:function-arity](/reference/fn/function-arity) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:function-annotations](/reference/fn/function-annotations) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:build](/reference/map/build) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:contains](/reference/map/contains) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:empty](/reference/map/empty) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:entries](/reference/map/entries) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:entry](/reference/map/entry) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:filter](/reference/map/filter) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:find](/reference/map/find) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:for-each](/reference/map/for-each) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:get](/reference/map/get) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:items](/reference/map/items) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:keys](/reference/map/keys) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:merge](/reference/map/merge) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:put](/reference/map/put) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:remove](/reference/map/remove) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [map:size](/reference/map/size) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:element-to-map-plan](/reference/fn/element-to-map-plan) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:element-to-map](/reference/fn/element-to-map) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:map-to-element](/reference/fn/map-to-element) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:append](/reference/array/append) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:build](/reference/array/build) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:empty](/reference/array/empty) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:filter](/reference/array/filter) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:flatten](/reference/array/flatten) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:fold-left](/reference/array/fold-left) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:fold-right](/reference/array/fold-right) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:foot](/reference/array/foot) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:for-each](/reference/array/for-each) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:for-each-pair](/reference/array/for-each-pair) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:get](/reference/array/get) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:head](/reference/array/head) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:index-of](/reference/array/index-of) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:index-where](/reference/array/index-where) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:insert-before](/reference/array/insert-before) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:items](/reference/array/items) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:join](/reference/array/join) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:members](/reference/array/members) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:of-members](/reference/array/of-members) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:put](/reference/array/put) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:remove](/reference/array/remove) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:reverse](/reference/array/reverse) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:size](/reference/array/size) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:slice](/reference/array/slice) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:sort](/reference/array/sort) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:sort-by](/reference/array/sort-by) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:sort-with](/reference/array/sort-with) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:split](/reference/array/split) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:subarray](/reference/array/subarray) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:tail](/reference/array/tail) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [array:trunk](/reference/array/trunk) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:jtree](/reference/fn/jtree) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:jkey](/reference/fn/jkey) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:jvalue](/reference/fn/jvalue) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:doc](/reference/fn/doc) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:doc-available](/reference/fn/doc-available) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:collection](/reference/fn/collection) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:uri-collection](/reference/fn/uri-collection) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:unparsed-text](/reference/fn/unparsed-text) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:unparsed-text-lines](/reference/fn/unparsed-text-lines) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:unparsed-text-available](/reference/fn/unparsed-text-available) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:unparsed-binary](/reference/fn/unparsed-binary) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:system-properties](/reference/fn/system-properties) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:environment-variable](/reference/fn/environment-variable) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:available-environment-variables](/reference/fn/available-environment-variables) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:parse-xml](/reference/fn/parse-xml) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:parse-xml-fragment](/reference/fn/parse-xml-fragment) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:serialize](/reference/fn/serialize) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:xsd-validator](/reference/fn/xsd-validator) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:parse-html](/reference/fn/parse-html) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:html-doc](/reference/fn/html-doc) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:parse-json](/reference/fn/parse-json) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:json-doc](/reference/fn/json-doc) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:json-to-xml](/reference/fn/json-to-xml) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:xml-to-json](/reference/fn/xml-to-json) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:parse-csv](/reference/fn/parse-csv) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:csv-doc](/reference/fn/csv-doc) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:csv-to-xml](/reference/fn/csv-to-xml) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:invisible-xml](/reference/fn/invisible-xml) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:load-xquery-module](/reference/fn/load-xquery-module) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:transform](/reference/fn/transform) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:op](/reference/fn/op) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:schema-type](/reference/fn/schema-type) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:type-of](/reference/fn/type-of) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:atomic-type-annotation](/reference/fn/atomic-type-annotation) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:node-type-annotation](/reference/fn/node-type-annotation) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:current-date](/reference/fn/current-date) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:current-dateTime](/reference/fn/current-dateTime) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:current-time](/reference/fn/current-time) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:default-collation](/reference/fn/default-collation) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:default-language](/reference/fn/default-language) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:implicit-timezone](/reference/fn/implicit-timezone) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:last](/reference/fn/last) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:position](/reference/fn/position) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:static-base-uri](/reference/fn/static-base-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:error](/reference/fn/error) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:trace](/reference/fn/trace) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:message](/reference/fn/message) | <span class="ref-badge ref-complete">Complete</span> | — |  |

### XSLT 4.0

| Function | Status | Documented | Summary |
|---|---|---|---|
| [fn:apply-templates](/reference/fn/apply-templates) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:current-group](/reference/fn/current-group) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:current-grouping-key](/reference/fn/current-grouping-key) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:current-merge-group](/reference/fn/current-merge-group) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:current-merge-key-array](/reference/fn/current-merge-key-array) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:current-merge-key](/reference/fn/current-merge-key) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:regex-groups](/reference/fn/regex-groups) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:regex-group](/reference/fn/regex-group) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:stream-available](/reference/fn/stream-available) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:accumulator-before](/reference/fn/accumulator-before) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:accumulator-after](/reference/fn/accumulator-after) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:document](/reference/fn/document) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:key](/reference/fn/key) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:map-for-key](/reference/fn/map-for-key) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:copy-of](/reference/fn/copy-of) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:snapshot](/reference/fn/snapshot) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:current](/reference/fn/current) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:unparsed-entity-uri](/reference/fn/unparsed-entity-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:unparsed-entity-public-id](/reference/fn/unparsed-entity-public-id) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:system-property](/reference/fn/system-property) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:available-system-properties](/reference/fn/available-system-properties) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:function-available](/reference/fn/function-available) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:type-available](/reference/fn/type-available) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [fn:element-available](/reference/fn/element-available) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:character-map](/reference/fn/character-map) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [fn:current-output-uri](/reference/fn/current-output-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |

### EXPath Binary 4.0

| Function | Status | Documented | Summary |
|---|---|---|---|
| [bin:hex](/reference/bin/hex) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:bin](/reference/bin/bin) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:octal](/reference/bin/octal) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:to-octets](/reference/bin/to-octets) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:from-octets](/reference/bin/from-octets) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:to-base64url](/reference/bin/to-base64url) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:from-base64url](/reference/bin/from-base64url) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:length](/reference/bin/length) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:part](/reference/bin/part) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:join](/reference/bin/join) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:insert-before](/reference/bin/insert-before) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:pad-left](/reference/bin/pad-left) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:pad-right](/reference/bin/pad-right) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:find](/reference/bin/find) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:infer-encoding](/reference/bin/infer-encoding) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:decode-string](/reference/bin/decode-string) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:encode-string](/reference/bin/encode-string) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:pack-double](/reference/bin/pack-double) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:pack-float](/reference/bin/pack-float) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:pack-integer](/reference/bin/pack-integer) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:unpack-double](/reference/bin/unpack-double) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:unpack-float](/reference/bin/unpack-float) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:unpack-integer](/reference/bin/unpack-integer) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:unpack-unsigned-integer](/reference/bin/unpack-unsigned-integer) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [bin:or](/reference/bin/or) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:xor](/reference/bin/xor) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:and](/reference/bin/and) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:not](/reference/bin/not) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:shift](/reference/bin/shift) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:rotate](/reference/bin/rotate) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:is-bit-set](/reference/bin/is-bit-set) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:set-bits](/reference/bin/set-bits) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [bin:count-bits-set](/reference/bin/count-bits-set) | <span class="ref-badge ref-complete">Complete</span> | — |  |

### EXPath File 4.0

| Function | Status | Documented | Summary |
|---|---|---|---|
| [file:name](/reference/file/name) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:last-modified](/reference/file/last-modified) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:size](/reference/file/size) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:exists](/reference/file/exists) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:is-dir](/reference/file/is-dir) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:is-file](/reference/file/is-file) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:is-absolute](/reference/file/is-absolute) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:copy](/reference/file/copy) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:create-dir](/reference/file/create-dir) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:create-temp-dir](/reference/file/create-temp-dir) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:create-temp-file](/reference/file/create-temp-file) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:delete](/reference/file/delete) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:move](/reference/file/move) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:append](/reference/file/append) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:append-binary](/reference/file/append-binary) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:append-text](/reference/file/append-text) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:append-text-lines](/reference/file/append-text-lines) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:read-binary](/reference/file/read-binary) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:read-text](/reference/file/read-text) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:read-text-lines](/reference/file/read-text-lines) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:write](/reference/file/write) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:write-binary](/reference/file/write-binary) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:write-text](/reference/file/write-text) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:write-text-lines](/reference/file/write-text-lines) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:parent](/reference/file/parent) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:children](/reference/file/children) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [file:descendants](/reference/file/descendants) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [file:list](/reference/file/list) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:list-roots](/reference/file/list-roots) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:resolve-path](/reference/file/resolve-path) | <span class="ref-badge ref-partial">Partial</span> | — |  |
| [file:path-to-native](/reference/file/path-to-native) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:path-to-uri](/reference/file/path-to-uri) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:dir-separator](/reference/file/dir-separator) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:line-separator](/reference/file/line-separator) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:path-separator](/reference/file/path-separator) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:temp-dir](/reference/file/temp-dir) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:base-dir](/reference/file/base-dir) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [file:current-dir](/reference/file/current-dir) | <span class="ref-badge ref-complete">Complete</span> | — |  |

### sxml extensions

| Function | Status | Documented | Summary |
|---|---|---|---|
| [exsl:node-set](/reference/exsl/node-set) | <span class="ref-badge ref-complete">Complete</span> | yes | Turns a variable's value into nodes an XSLT 1.0 stylesheet can navigate. sxml has no result tree fragments, so it … |
| [exsl:object-type](/reference/exsl/object-type) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [tree-sitter:languages](/reference/tree-sitter/languages) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [tree-sitter:parse](/reference/tree-sitter/parse) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [exi:parse](/reference/exi/parse) | <span class="ref-badge ref-complete">Complete</span> | — |  |
| [exi:serialize](/reference/exi/serialize) | <span class="ref-badge ref-complete">Complete</span> | — |  |
