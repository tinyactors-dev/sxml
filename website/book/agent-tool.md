<!-- Generated from docs/book/book.xml. -->

# Give an agent the same calculation

Ask an agent to compare three recurring extra payments and show its work. The calculation already has inputs, defaults, and outputs. [`mcp.mjs`](/book/listings?file=base%2Fmcp.mjs) exposes them as an MCP tool named `compare_payments`. [`server.mjs`](/book/listings?file=base%2Fserver.mjs) connects the handler to standard input and output.

## Discover the contract

Run the conversation in [`mcp-cases.ndjson`](/book/listings?file=mcp-cases.ndjson). The browser passes each line to the same handler the local server uses. The file includes initialization, the client’s initialized notification, a discovery request, and two tool calls.

<BookExercise :config="{&quot;engine&quot;:&quot;mcp&quot;,&quot;program&quot;:&quot;&quot;,&quot;module&quot;:&quot;\/book\/assets\/base\/mcp.mjs&quot;,&quot;file&quot;:&quot;mcp-cases.ndjson&quot;}" />

::: details Run in a terminal

```sh
node base/server.mjs < mcp-cases.ndjson
```

:::

Look at the reply with `"id":2`. `tools/list` describes an array of up to twelve scenarios. Each scenario is an object whose keys come from the module’s `inputs`. Bounds and defaults come from that same metadata. For instance, `termMonths` is an integer from 1 through 360. The output schema describes a result for each scenario using the module’s summary fields.

## Read the result and check an error

The first tool call sends just the amounts to vary. This is the request’s `params` object.

```json
{
  "name": "compare_payments",
  "arguments": {
    "scenarios": [{"monthlyExtra": 0}, {"monthlyExtra": 200}, {"monthlyExtra": 400}]
  }
}
```

The server calls `calculate` for each object. In reply 3, `result.structuredContent.results` contains the summaries in request order. The `scenario` field is the one-based position, so scenario 3 is the 400 case. The text content contains the same result serialized as JSON for clients that consume text.

- Scenario 1, 0 extra, pays off in month 360 with $223,814.85 in interest.
- Scenario 2, 200 extra, pays off in month 269 with $158,889.34 in interest.
- Scenario 3, 400 extra, pays off in month 216 with $124,307.81 in interest.

From those values, the agent can report that going from 200 to 400 saves 53 months and $34,581.53 in interest. Reply 4 has `result.isError` because its scenario sets the term to zero. Its message says `Term (months) must be an integer from 1 to 360`. A caller can correct the value and send the same tool call again.

## Ask a client to use the tool

In a client that supports local stdio MCP servers, configure `node` to launch the absolute path to `base/server.mjs`. In clients with an `mcpServers` JSON configuration, the entry typically looks like this.

```json
{
  "mcpServers": {
    "loan-workbook": {
      "command": "node",
      "args": ["/absolute/path/to/base/server.mjs"]
    }
  }
}
```

Try this prompt. *Use compare_payments to compare recurring extras of 0, 200, and 400 with the default loan terms. Give the payoff month and total interest from each tool result. How many months and how much interest does 400 save compared with 200?*

The saved conversation gives you a way to review the numbers even when the agent phrases the answer differently. [`verify.mjs`](/book/listings?file=verify.mjs) checks discovery, compares structured results with direct module calls, and checks for the input error. The browser table and the tool response now give you two ways to inspect what happens when you [change the source spreadsheet](/book/change-the-workbook).

