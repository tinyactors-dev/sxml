# DWARF reader

The app walks DIEs and their attributes in DWARF 5 compile units. The inputs are logical sections with relocations already applied. The consumer sees typed WIT events. The generated library reads each section on demand through a 512-byte page cache and stores abbreviation declarations in a per-reader index keyed by table offset and local code. A second unit referring to the same table reuses that index.

## Run it

Run these commands from the scratch boundary-compile directory with its build toolchain.

```sh
. /tmp/sxml-boundary-env
./compile dwarf --out build/dwarf
cc -gdwarf-5 -O0 tests/dwarf/tiny.c -o /tmp/dwarf-tiny
node examples/dwarf-names.mjs /tmp/dwarf-tiny
python tests/dwarf/check.py
python tests/dwarf/authoring.py
```

The example host uses GNU objcopy to extract decompressed sections from a linked ELF executable or shared library, then serves pages to the standalone JS module. The included two-function program yields the following names.

```text
subprogram main
subprogram twice
parameter x
```

The build produces build/dwarf/dwarf.h, libdwarf.a, dwarf.wasm (Component Model), and js/dwarf.js. See ../tests/dwarf/read.c and ../tests/dwarf/read.mjs for complete native and JS callers. The native archive links after the caller objects. Its unresolved symbols are boundary_alloc, boundary_free, examples_debuginfo_sections_size, and examples_debuginfo_sections_read_at.

## Application files

| Application source | Role |
| --- | --- |
| [package.xml](package.xml) | Orders validation, transformations, and compilation |
| [interface.xml](interface.xml) | Describes section access, reader lifetime, typed events, values, and diagnostics in the WIT profile |
| [tables/forms.xml](tables/forms.xml) and [tables/forms.xsd](tables/forms.xsd) | Define form encodings and their constraints, including unique codes and which encodings require a section or length |
| [reader.xml](reader.xml) | Defines unit bounds, abbreviation-table construction, traversal, and resumption at the next attribute |
| [lower.xsl](lower.xsl) | Derives discriminants from the interface and specializes the form table into a cursor plan |
| [binding.xml](binding.xml) | Maps reader state into public event fields |

The compiler resolves `$toolkit/` references in the manifest against its own installation. The shared [interface schema](../wit/interface.xsd) validates the contract. The [WIT serializer](../wit/serialize.xsl) emits text for wit-bindgen. The [projection schema](../schemas/projection.xsd) validates the shape of the field mapping. [Schematron rules](../schemas/projection.sch) check its coverage against the public interface. The [cursor schema](../schemas/cursor.xsd) validates the generated plan, including state-transition targets.

An author with an existing text WIT contract can prepend the following step, then point the interface validation, serialization and interface-uri parameters at `$build/contract.xml`. The [iXML grammar](../wit/interface.ixml) parses the declarations used here, including nested result and option types. This is a local grammar for a subset of WIT. wit-bindgen resolves WIT names and generates the ABI.

```xml
<ixml source="contract.wit" grammar="$toolkit/wit/interface.ixml" output="contract.xml"/>
```

The app consists of the seven XML-family files above. The XQuery reference, native and JS test callers, and ELF example live outside the package. The shared compiler still implements cursor operations, compiles their integer expressions, and emits C and WIT glue. The XML vocabulary exposes the operations supported by that backend.

## Data contract

Supply a stable object ID, byte order, and immutable logical sections that remain available for the reader's lifetime and while consuming returned spans. Report an absent section as length zero. A read-at request must return exactly the requested number of bytes. For native hosts, transfer the returned buffer to the reader and allocate it compatibly with boundary_free. The section callbacks represent a 64-bit position with low and high u32 words to accommodate the wasm2js import ABI. All offsets returned in events are u64.

Call next until it returns an empty option or a diagnostic. Both terminal results are stable. Unit offsets and section spans count bytes from the start of the named section. A unit-ref value is relative to the start offset of the enclosing unit. String spans exclude the trailing NUL. The caller chooses how to decode their bytes. Release the owning reader handle after use.

The implemented profile accepts DW_UT_compile, either endianness, DWARF32 or DWARF64 lengths and offsets, and address sizes of 1, 2, 4, or 8. The form table enumerates the supported encodings. Unrecognized form codes stop decoding at the attribute's offset. Numeric tags and attribute names are preserved. Expression locations and blocks are exposed as spans. Indexed forms, split/type units, line programs, expression evaluation, and semantic reference validation are outside this slice. Host allocation failure traps as in the other scratch packages.

## Evidence

The test rebuilds a GCC fixture, compares native and standalone JS event traces to the XQuery reference, and checks DIE offsets, codes, tags, and names against readelf. It also executes the actual Wasm component. Additional fixtures cover both byte orders and offset widths, a sparse string section above 4 GiB, maximum u64, implicit negative constants, repeated and distinct abbreviation tables, and malformed streams. The final test adds the standard DW_FORM_ref_udata as one form-table row in a temporary copy and rebuilds both targets.

[DWARF 5 Standard, chapter 7](https://dwarfstd.org/doc/DWARF5.pdf)
