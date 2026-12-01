# Performance work

Use native instruction counts for evaluator and runtime experiments. Count
executed instruction references with Callgrind's `Ir` event from a C driver.
Keep parsing, compilation, fixture preparation, warm-up, and verification
outside the measured region unless one of them is the operation under study.
Build comparisons with the same compiler, flags, and inputs.

1. **Start with a workload.** Pick a query, transform, or validation that
   resembles real use. Check the result independently. Use different input
   shapes where an algorithm might scale differently, such as a wide graph
   and a chain.
2. **Count and attribute.** Record the whole operation before optimizing.
   Use the call graph to identify which stages account for a material share.
   Estimate how much the whole workload can gain if the candidate work goes
   away. If a local counter improves and the representative workloads
   barely move, record the result and test the next hypothesis.
3. **Run controls before redesigning the runtime.** Keep the workload and
   result fixed. Change one boundary at a time, such as fusing a loop while
   retaining XDM values, then changing the representation. Charge setup or
   conversion to any proposed optimization that repeats it in production.
4. **Implement and verify.** Put a proven improvement in the shared
   evaluator or IR pass where the semantics are shared. State the conditions
   under which it applies. Exercise errors, result order, demand and limits,
   and run the relevant language tests. Recount the original workloads
   through their normal entry points and report regressions alongside gains.
5. **Record the decision.** Save the fixture, run command, compiler and
   flags, instruction counts, and the reason for proceeding. Revisit small
   operations when the profile shows they matter to a target workload.

In the graph experiment, removing a task copy and redundant map lookups
saved roughly 5% overall. Fusing the adjacency scan with membership checks
more than halved the instruction count on the wide graph. Rebuilding an
ordered visited map in bulk helped the wide graph and cost more on the
chain. Those controls made loop fusion a stronger candidate than further
tuning of individual lookups, and showed where a bulk map strategy would
need a workload-sensitive choice.

[Native benchmark driver and results](../tests/bench/instructions/README.md)
