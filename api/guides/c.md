# Embed SXML in C

Drop two C17 files into your project like SQLite, or link a prebuilt static or shared library archive from GitHub Releases. No CMake or package manager required.

## Option 1: Drop in the two-file amalgamation

Every GitHub Release ships `sxml-amalgamation-0.7.1.tar.gz` containing two self-contained C17 files: `sxml.h` and `sxml.c`. Copy them next to your source file and compile with your C compiler:

```sh
curl -fsSLO \
  https://github.com/tinyactors-dev/sxml/releases/download/v0.7.1/sxml-amalgamation-0.7.1.tar.gz
tar -xzf sxml-amalgamation-0.7.1.tar.gz
cc -std=c17 -O2 c-quickstart.c \
  sxml-amalgamation-0.7.1/sxml.c \
  -I sxml-amalgamation-0.7.1 -lm -o queued_jobs
./queued_jobs
```

The example prints `Queued jobs: 1`. The amalgamation includes XML, HTML, XPath 4.0, XQuery 4.0, XSLT 4.0, XSD 1.1, Schematron, EXI, iXML, and all built-in tree-sitter source grammars with zero external dependencies beyond the C17 standard library and `-lm`.

## Option 2: Link a prebuilt static or shared library

For faster incremental builds, download the platform archive `sxml-lib-0.7.1-<target>.tar.gz` (or `.zip` on Windows) from [GitHub Releases](https://github.com/tinyactors-dev/sxml/releases/tag/v0.7.1). Available targets are `x86_64-linux`, `aarch64-linux`, `x86_64-macos`, `aarch64-macos`, `x86_64-windows`, and `aarch64-windows`.

Each archive includes `include/sxml.h`, the individual `include/sxml/*.h` headers, a merged static archive (`lib/libsxml.a`), and a dynamic library (`lib/libsxml.so`, `lib/libsxml.dylib`, or `bin/libsxml.dll` with `lib/libsxml.dll.a`).

Static link (Linux and macOS):

```sh
tar -xzf sxml-lib-0.7.1-x86_64-linux.tar.gz
cc -std=c17 -O2 c-quickstart.c \
  -I sxml-lib-0.7.1-x86_64-linux/include \
  sxml-lib-0.7.1-x86_64-linux/lib/libsxml.a -lm -o queued_jobs
./queued_jobs
```

Dynamic link (Linux):

```sh
cc -std=c17 -O2 -DSXML_SHARED c-quickstart.c \
  -I sxml-lib-0.7.1-x86_64-linux/include \
  -L sxml-lib-0.7.1-x86_64-linux/lib -lsxml \
  -Wl,-rpath,'$ORIGIN/sxml-lib-0.7.1-x86_64-linux/lib' \
  -o queued_jobs
./queued_jobs
```

On macOS, replace the rpath flag with `-Wl,-rpath,@executable_path/sxml-lib-0.7.1-aarch64-macos/lib`. On Windows (MinGW or clang), link with `-DSXML_SHARED -L lib -lsxml` and keep `bin/libsxml.dll` beside the executable.

Include `sxml.h` for the full public C surface, or include individual headers such as [processor and host services](/reference/c/processor), [XPath](/reference/c/xpath), [XQuery](/reference/c/xquery), or [XSLT](/reference/c/xslt). Use the [public API index](/reference/c/) to look up any symbol.

The executable is also a reasonable boundary for a one-off native job. Choose the [CLI](/reference/cli/) when the inputs and outputs are already files or pipeline streams.

## Parse a document and evaluate XPath

Create a processor with [`sxml_processor_create`](/reference/c/processor#sxml_processor_create). Parse XML with [`sxml_processor_parse_document`](/reference/c/processor#sxml_processor_parse_document), compile once with [`sxml_xpath_expression_create`](/reference/c/xpath#sxml_xpath_expression_create), and pass a dynamic context to [`sxml_xpath_expression_evaluate`](/reference/c/xpath#sxml_xpath_expression_evaluate). This example counts the selected nodes using [`sxml_sequence_count`](/reference/c/xdm#sxml_sequence_count).

```c
#include <inttypes.h>
#include <stdio.h>

#include "sxml.h"

int main(void) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = NULL;
    sxml_xpath_expression *expression = NULL;
    sxml_status status = sxml_processor_create(
        allocator, &(sxml_processor_configuration){.allocator = allocator},
        &processor);
    if (status != SXML_STATUS_OK) {
        fprintf(stderr, "Processor initialization failed (%d)\n", (int)status);
        return 1;
    }

    sxml_item document;
    status = sxml_processor_parse_document(
        processor, &(sxml_xml_parse_request){
            .input = SXML_BYTE_VIEW_FROM_LITERAL(
                "<jobs><job status='queued'/><job status='done'/></jobs>"),
        }, &document);
    if (status == SXML_STATUS_OK) {
        sxml_sequence context = sxml_sequence_from_item(document);
        status = sxml_xpath_expression_create(
            allocator, &(sxml_xpath_expression_configuration){
                .processor = processor,
                .expression_text = SXML_BYTE_VIEW_FROM_LITERAL(
                    "/jobs/job[@status = 'queued']"),
            }, &expression);
        if (status == SXML_STATUS_OK) {
            sxml_sequence result;
            status = sxml_xpath_expression_evaluate(
                expression, &(sxml_xpath_evaluation_request){
                    .dynamic_context = {
                        .has_context_value = true,
                        .context_value = context,
                    },
                }, &result);
            if (status == SXML_STATUS_OK) {
                uint64_t count;
                status = sxml_sequence_count(result, NULL, &count);
                if (status == SXML_STATUS_OK) {
                    printf("Queued jobs: %" PRIu64 "\n", count);
                }
                sxml_sequence_release(result);
            }
        }
        sxml_xpath_expression_destroy(expression);
        sxml_sequence_release(context);
    }
    sxml_processor_destroy(processor);
    if (status != SXML_STATUS_OK) {
        fprintf(stderr, "Query failed (%d)\n", (int)status);
        return 1;
    }
    return 0;
}
```

An owned result can keep a document or compiled function alive. Release the sequence, expression, and document before calling [`sxml_processor_destroy`](/reference/c/processor#sxml_processor_destroy). Functions that take a result out pointer generally document what happens to it on failure. Check the returned status before reading it.

For input bytes and query text, the examples use [`SXML_BYTE_VIEW_FROM_LITERAL`](/reference/c/view#SXML_BYTE_VIEW_FROM_LITERAL). At an I/O boundary, construct an [`sxml_byte_view`](/reference/c/view#sxml_byte_view) with the actual byte count.

## Grow from a single query

- Keep a compiled expression in the same processor for repeated inputs. Bind runtime values rather than interpolating them into the source text.
- Use [`sxml_error_record`](/reference/c/status#sxml_error_record) for language errors and [`sxml_diagnostic`](/reference/c/status#sxml_diagnostic) for parser failures. Store the input or source name if the diagnostic should let a user navigate back to the original file.
- Use [`sxml_serialize_sequence`](/reference/c/serialize#sxml_serialize_sequence) with an [`sxml_output_stream`](/reference/c/serialize#sxml_output_stream) to send results to a host sink.
- Use [streaming](/guide/streaming) for forward-only projections, [snapshot storage](/guide/storage) for prepared bytes, and [host policy](/guide/hosts) before exposing the evaluator to external inputs.

## Build from source with CMake (optional)

If you prefer to vendor the full repository and build from source with CMake 3.24+ and a C17 compiler:

```sh
git clone --depth 1 --branch v0.7.1 --recurse-submodules https://github.com/tinyactors-dev/sxml.git
```

Save [CMakeLists.txt](/api/examples/CMakeLists.txt) and [c-quickstart.c](/api/examples/c-quickstart.c) next to that checkout:

```cmake
cmake_minimum_required(VERSION 3.24)
project(queued_jobs LANGUAGES C)

add_subdirectory(sxml EXCLUDE_FROM_ALL)
add_executable(queued_jobs c-quickstart.c)
target_compile_features(queued_jobs PRIVATE c_std_17)
target_link_libraries(queued_jobs PRIVATE sxml)
if(UNIX)
    target_link_libraries(queued_jobs PRIVATE m)
endif()
```

```sh
cmake -S . -B build -G Ninja
cmake --build build --target queued_jobs
./build/queued_jobs
```

## Ownership and call boundaries

Record which handles are owned, borrowed for a call, or borrowed until an owner changes state. On failure unwind allocations acquired so far in reverse order. A value from one processor cannot serve as a variable, focus, or schema type in another. Maintain each processor and compiled program on its owning thread per the header contracts. Use native concurrency around separate processor instances and host state whose thread policy you control.
