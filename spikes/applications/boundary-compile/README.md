# Boundary compilation experiment

A package has a WIT interface, an executable meaning, and a declaration of when data becomes available. The same build driver accepts the packages below and the DWARF reader. Outputs in build/ include a native header and archive, a WebAssembly component, an ES module and TypeScript declarations. The ES module uses typed-array linear memory and runs with WebAssembly disabled.

| Package | Build inputs | Instance inputs | Call inputs and results |
| --- | --- | --- | --- |
| argv | Option vocabulary, iXML numeric grammar, result stylesheet | None | A list of words yields options or a diagnostic. Operand indexes are one-based; diagnostic offsets count UTF-8 bytes. |
| links | WIT XML and the check-page stylesheet | Canonical sitemap keys supplied to the checker constructor | One source URL and its resolved link records yield missing-page diagnostics in source order. |
| citations | WIT XML and document checking rules | An empty bibliography | Define and resolve calls return duplicate definitions and unresolved citations. |
| h2 | Binary layout and frame rules | Peer role supplied to the parser constructor | Input chunks yield frames and status. Finish detects truncation. A separate pure export reads a header or reports how many more bytes it needs. |

**Start with h2/interface.wit, h2/layout.xqm and h2/kernels.xq.** They specify the external result, interpret the private vocabulary over real octets, and specialize the known layout respectively. The public frame record renames the wire field `type` to `kind`. A generated projection checks that every WIT result field is assigned. Both targets use the same projection. An out-of-range conversion traps.

The [DWARF experiment](dwarf/README.md) extends the same build command to runtime abbreviation tables, resumable traversal and 64-bit paged section reads. Its application supplies XML, XSD and XSLT. The shared toolkit imports text WIT via iXML or reads the XML interface directly.

## Build and call

The checkout uses its sibling scratch examples as source inputs. Build tools used here are SXML, wit-bindgen 0.46.0, Zig 0.14.1, jco 1.16.0, a native C compiler, ar, Python 3 and Node 24. The collection compiler uses Python lxml for source-line diagnostics. Put these on PATH or set SXML, WIT_BINDGEN, ZIG, JCO, CC, AR and NODE. This session's tool paths and writable Zig cache settings are in /tmp/sxml-boundary-env. The built JS modules need none of the build tools.

```sh
cd /workspace/scratch/boundary-compile
. /tmp/sxml-boundary-env
./compile argv --out build/argv
./compile links --out build/links
./compile h2 --out build/h2
./compile citations --out build/citations
```

Select `--target native` to build just the C library or `--target js` for the component and JS. The generated JS exports an instantiate function. Each call creates an independent component instance.

```js
import {instantiate} from "./build/argv/js/argv.js";
const {api} = await instantiate({});
const opts = api.parse(["-v", "--jobs=04", "Ada Lovelace.txt", "", "--", "--draft"]);
// opts.files is Uint32Array [3, 4, 6]. WIT result errors throw with a diagnostic in .payload.
```

```js
import {instantiate} from "./build/h2/js/htwo.js";
const {api} = await instantiate({});
api.readHeader(Uint8Array.of(0, 0));  // { tag: "need-more", val: 7 }
const parser = new api.Parser("server");
try {
  const batch = parser.feed(Uint8Array.of(0,0,0,4,0,0,0,0,0));
  // batch.frames[0].kind is SETTINGS (4). A batch preserves frames preceding an error.
  parser.finish();
} finally { parser[Symbol.dispose](); }
```

For native consumers, implement boundary_alloc(size_t) and boundary_free(void *), include the generated header, and pass the archive after the caller objects. Borrow inputs for the duration of a call. Returned lists/records own storage; release them with the generated type-specific free functions. Constructors copy persistent inputs. Borrow a live resource with its rep function; release its owning handle once using drop_own. Native handles use pointer-sized representations. A resource is thread-confined unless its host serializes access. Out-of-memory is a trap in this prototype. WIT list lengths must fit in u32.

## Executable meanings and specialization

- The argv reference evaluates the original XQuery scanner and result stylesheet. The new vocabulary module interprets option spellings, the grammar shape and the supported projection. It emits ordinary XPath byte comparisons. A handwritten portable scanner implements word consumption, diagnostics and the accumulator.
- The link stylesheet maps the public interface to typed iteration, set insertion, membership tests and result construction. The compiled constructor owns its string keys. The website host adapter extracts the sitemap and link observations with the original SXML queries and resolves URLs with the WHATWG URL API.
- The [collection profile](collections/README.md) also compiles the citation application. The test copies a fingerprinted compiler snapshot into an isolated folder and builds the application using only its XML documents and stylesheet.
- The H2 reference interprets bit positions from the supplied layout. Build-time queries specialize record fields to bounded XPath over an octet sequence and emit the frame-sequence guards. The existing C chunk driver and a resource adapter handle suspension and ownership. The JS message adapter composes the WIT framing resource with the earlier payload/HPACK implementation. Its receive-limit changes apply between feed calls. The native public library emits wire frames.

The shared kernel language consists of a typed function signature plus an XPath expression. Octets map to an ordered sequence of unsigned bytes; indexing starts at one. Supported operators include count, constant positional selection, not, and/or, integer comparisons, addition, multiplication, idiv and mod. Arithmetic needs a proof that results fit u32. Byte access needs a minimum length supplied at a checked entry or established by a preceding length test. Rich shapes cross the ABI as WIT lists, records, variants and resources. Reference fixtures represent lists as arrays, records as maps and variant cases as tag/value maps. The fixture driver is for differential evaluation; deployed kernels operate on typed data.

The build first runs the package's XQuery stages and checks the XPath kernels. It lowers these to portable C and links declared C sources. wit-bindgen supplies public layouts and component lifting/lowering. The native build adapts its pointer/resource ownership helpers for a freestanding host. The JS build uses Zig, the Component Model and jco's wasm2js path. JS uses an embedded allocator; Allocation overhead and throughput remain unmeasured. Changes to trusted package build queries can use SXML's normal build-time capabilities. The driver accepts the WIT and kernel patterns exercised here. It does not derive arbitrary recursion, resource state or HPACK from XQuery.

## Checks

```sh
node tests/js.mjs
python tests/reference.py
python tests/new_vocabulary.py
cc -std=c11 -Ibuild/argv -Ibuild/links -Ibuild/h2 tests/native.c \
  build/argv/libargv.a build/links/liblinks.a build/h2/libhtwo.a -o /tmp/bc-native-test
/tmp/bc-native-test
node build/links/adapters/site.mjs BUILT_WEBSITE https://sxml.tinyactors.dev
```

The website command needs SXML and a local VitePress build with sitemap.xml. It exits 1 on findings. build/links/audit.json records verification against the earlier local website build. The held-out test creates a package from WIT, a two-field meter vocabulary and one XQuery. It swaps field positions, regenerates, executes both native and JS callers, and checks rejection of a read past the declared record width.
