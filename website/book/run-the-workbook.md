<!-- Generated from docs/book/book.xml. -->

# Run the workbook three ways

Open [the loan workbook](/book/assets/loan.xlsx) in Excel or LibreOffice Calc. Change `B5`, the recurring extra payment, from 200 to 400. The payoff month in `D3` moves earlier. Make the same change in [the web app](/book/assets/calculator.html). The app uses code generated from the worksheet formulas.

## What the three runs share

The workbook starts with a principal of 240,000, an annual rate of 0.05, a term of 360 months, and a recurring extra payment of 200. At those inputs it gives a scheduled payment of 1,288.37, a payoff in month 269, and 158,889.34 in interest. This is an example calculation with explicit rounding rules.

The spreadsheet recalculates cells directly. The browser runs generated JavaScript. An agent calls the same generated calculation through a local MCP server. That last route can compare several changes in one call.

## Run the tool locally

[Download and extract the examples](/book/assets/workbook-compiler.tar.gz). The compiled files are already in the archive. With Node.js installed, run this from the extracted directory. Each line is a separate request or notification.

```sh
node base/server.mjs <<'JSON'
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25"}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"compare_payments","arguments":{"scenarios":[{"monthlyExtra":0},{"monthlyExtra":200},{"monthlyExtra":400}]}}}
JSON
```

In the second reply, look at `result.structuredContent.results`. Each result has the input scenario’s index, the scheduled payment, the payoff month, and total interest. The spreadsheet and the browser can independently check the values an agent quotes.

## Before you build

The rest of the book assumes the sxml CLI is on your path. [Get sxml 0.4.0](https://github.com/tinyactors-dev/sxml/releases/tag/v0.4.0), or set `SXML` to the full path of your build. The shell examples also use `zip`, `unzip`, Node.js, and a TypeScript compiler on your path. Use `TSC` to point at a particular `tsc`. LibreOffice is needed only to refresh the independent comparison data.

