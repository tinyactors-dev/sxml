# Host services and limits

The native host chooses allocation, files, clocks, resolution and output. A browser or JavaScript host supplies a narrower set through the Wasm binding.

## Decide which effects a program needs

Use [`sxml_processor_configuration`](/reference/c/processor#sxml_processor_configuration) for native resource lookup, allocation, time and traces. Use [`ProcessorOptions`](/reference/javascript/exports#api-processoroptions) and [`Resolver`](/reference/javascript/exports#api-resolver) from JavaScript. Relevant functions include [`fn:doc`](/reference/fn/doc), [`fn:collection`](/reference/fn/collection) and [`fn:unparsed-text`](/reference/fn/unparsed-text). A stylesheet or module import can require resolution during compilation. A query can require it again at evaluation.

Start with in-memory data for reproducibility. Resolve URIs from an application catalog where possible, and distinguish a resource absent under policy from transport errors. Grant write or collection access at the host boundary. The CLI explains [file access](/reference/cli/xquery#option-allow-file-access) and [update output](/reference/cli/xquery#option-allow-put) separately.

## Account for memory and time

The processor allocates compiler and runtime state. An optional document allocator can isolate retained trees and associated storage. Native arena allocations group objects whose lifetimes match. Wasm incurs its own linear-memory and marshaling costs, and releasing an object makes its memory reusable within the module. Large synchronous browser calls belong in a worker.

Set budgets at multiple boundaries. Parser limits account for expanded input and nesting. Runtime limits constrain work and depth. Buffers, callbacks and serialization also need budgets sized for the host environment.

## Resolver and memory contract

Make operation kind, normalized URI and base URI explicit. Scope caches and credentials to the caller's authority. Apply the same decision to redirects and imports. Return resource bytes with an ownership and release policy matching the callback contract. Verify lifetimes of allocator state and its writable ranges. Measure source bytes, retained tree, item heap, staging and output separately before trading one memory policy for another.
