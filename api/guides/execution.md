# How queries and transformations work

Choose an expression or program, supply the data it runs against, and decide how to consume its result.

## Choose a language

[XPath](/reference/xpath) finds or computes values. Use it to select every queued job in a document.

[XQuery](/reference/xquery) can turn that selection into a report. A FLWOR expression lets you write the work in stages. This one loops over jobs, filters by status, sorts by name, and returns each name.

```xquery
for $job in /jobs/job
where $job/@status = 'queued'
order by $job/@name
return string($job/@name)
```

[XSLT](/reference/xslt) lets you write rules for reshaping a document. For the same jobs input, you could write a rule that turns every job element into an item in an HTML list.

## Understand what travels through a query

An XML document becomes a tree of nodes. In `<jobs><job status="queued"/></jobs>`, the `jobs` element is the parent, `job` is its child, and `status` is an attribute on `job`. XDM is the shared data model that lets a query work with this tree alongside values like strings and numbers. An XDM sequence can contain nodes, atomic values, arrays, maps, or functions. A sequence of three integers is different from one array item that happens to contain three integers. Use [`fn:parse-xml`](/reference/fn/parse-xml) or [`fn:parse-json`](/reference/fn/parse-json) when turning text into values inside an expression. Use [serialization](/guide/formats) to make output for a person or another process.

When you compile a query, its static context tells the compiler what prefixes and variable names mean. When you run it, its dynamic context supplies the document to search and the values for that run. The same compiled program can be evaluated against different trees with the same static context. Use [prepared values](/guide/storage) for an application-specific reusable projection.

## Follow the execution path

Front ends lower language constructs to shared expression and execution representations. Planning uses facts such as types, cardinality, order and the demand of consumers. For example, [`fn:exists`](/reference/fn/exists) can stop after its first result, and a repeated lookup of a typed attribute may use a retained index. Supported regions can run on the register VM. Other constructs use the general evaluator. Inspect [`sxml xquery --explain`](/reference/cli/xquery#option-explain) when benchmarking a particular shape, and compare answer equality before interpreting its performance.

## Execution contract

Resolve QNames and static types before sharing a plan. At runtime seed a dynamic frame with focus and externally bound values. A producer may yield a prefix only if the consumer permits it. Preserve result order, node identity, effective boolean value, and required observable error behavior across traversal and rewrite choices. Preserve the general evaluator as the semantic fallback and compare optimized and fallback outputs, including errors and empty inputs. Track parse, compile, evaluate, and serialize separately in measurements.
