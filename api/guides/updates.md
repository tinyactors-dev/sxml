# Update a document with XQuery

Use updating expressions to describe changes to a tree, then choose how the application receives and publishes the updated document.

## Apply updates before publishing

Query an XML tree to locate a target, then use an updating expression such as `insert node`, `delete node`, or `replace value of node`. During evaluation the engine collects changes in a pending update list and applies them to produce a new tree. An ordinary query can return XDM results, while an updating query uses an update delivery path.

```xquery
replace value of node /jobs/job[@name = "build"]/@status with "done"
```

Use [CLI XQuery](/reference/cli/xquery) to write the resulting context document to stdout or a separate output file. In JavaScript, check [`XQuery.isUpdating`](/reference/javascript/xquery#api-xquery-isupdating) and supply [`UpdateSink.updatedTree`](/reference/javascript/exports#api-updatesink-updatedtree) to receive the new value and its original. C callers use the [XQuery C API](/reference/c/xquery) and a configured update sink.

## fn:put {#fn-put}

The function schedules the storage of a document or element at a URI. The native application handles delivery through its put callback. The CLI exposes the explicit [allow-put option](/reference/cli/xquery#option-allow-put) and the JavaScript binding calls [`UpdateSink.putDocument`](/reference/javascript/exports#api-updatesink-putdocument). The update fails with `FOUP0002` when no destination is available. If an application needs multiple outputs to become visible as a unit, stage and coordinate publication in the host.

See the [XQuery Update specification](https://www.w3.org/TR/xquery-update-30/#id-func-put) for argument constraints and the pending update list semantics.
