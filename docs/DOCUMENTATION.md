# Maintain the website’s API documentation

The website builds guides and references from the repository. Edit the
source XML, examples, help or public declarations, then run the site
build. The generated Markdown and downloads are ignored by Git.

| Content | Authoring source |
| --- | --- |
| Task-based guides and contracts for implementers | [guides.xml](../website/documentation/guides.xml) |
| Module introductions and context for C entries | [modules.xml](../website/documentation/modules.xml) and [notes.xml](../website/documentation/notes.xml) |
| JavaScript context beyond the declaration comments | [javascript-notes.xml](../website/documentation/javascript-notes.xml) |
| Glossary and inline definitions | [glossary.xml](../website/documentation/glossary.xml) |
| Runnable quickstarts | [examples](../website/documentation/examples/) |
| CLI syntax and options | [command descriptors](../apps/sxml/program.c) and the [help snapshots](../website/documentation/cli-help/) |
| CLI recipes and examples | [CLI README](../apps/sxml/README.md) |
| JavaScript recipes | [binding README](../bindings/javascript/README.md) |

Use inline code for an API name in a guide. The generator links names
to their references, such as a C identifier, a JavaScript member in
`Class.member` form, or a language function with its namespace prefix.
Code blocks retain executable source. A section with `audience="agent"`
appears as an expandable implementation contract on the website and
as a regular section in the raw Markdown linked from `/llms.txt`.

The glossary is generated as a page and an agent-readable download from
the same entries. Give each term a stable ID, a short definition, and a
guide URL. Add `inline="yes"` and one or more exact `alias` strings to
show a popover on the first plain-text occurrence in a guide. Headings,
links, and code examples keep their original text. For an explicit
glossary link, use `/guide/glossary#TERM-ID`.

The C reference uses Clang's C17 declarations, public macros and
documentation comments. The JavaScript reference and TypeScript
downloads use the compiler's package export inventory and declarations.
If a declaration has no prose, add its contract to the source or its
notes file. Describe why a reader would use it and the ownership,
capability or error rules they should check.

When changing a CLI command, rebuild the executable, then refresh the
help snapshots. CI compares the snapshots against the built CLI.

```sh
cmake --preset release
cmake --build --preset release
tools/document-cli.sh build/release/apps/sxml --write
npm ci --prefix website
npm run --prefix website build
```

The site build requires Clang on PATH. Set `CLANG` to an explicit binary
if needed. It checks generated anchors, cross-links, CLI options and
source URLs. GitHub source links use the published build's commit and
declaration line. The publication workflow writes that commit into
`/build.json` for verification.
