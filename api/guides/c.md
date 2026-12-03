# Embed SXML in C

Use the C library when your application needs direct access to XDM values, control over resources, or a custom reader, storage source, or output sink.

## Link the library

For a minimal native project, create a directory and vendor the source:

```sh
mkdir sxml-demo
cd sxml-demo
git clone --depth 1 --branch v0.5.0 --recurse-submodules https://github.com/tinyactors-dev/sxml.git
```

Save the [CMakeLists.txt](/api/examples/CMakeLists.txt) and [c-quickstart.c](/api/examples/c-quickstart.c) files next to that checkout. The CMake file links the public target:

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

Configure and build with CMake 3.24 or newer, a C17 compiler and Ninja. From a POSIX shell:

```sh
cmake -S . -B build -G Ninja
cmake --build build --target queued_jobs
./build/queued_jobs
```

The example prints `Queued jobs: 1`. On Windows, run the generated `queued_jobs.exe`. To build against another release or the development branch, change the checkout and use the matching API declarations.

Include the headers for the parts you use. Start with [processor and host services](/reference/c/processor), then add [XPath](/reference/c/xpath), [XQuery](/reference/c/xquery), or [XSLT](/reference/c/xslt). Use the [public API index](/reference/c/) to look up an identifier you encounter in an example.

The executable is also a reasonable boundary for a one-off native job. Choose the [CLI](/reference/cli/) when the inputs and outputs are already files or pipeline streams.

## Parse a document and evaluate XPath

Create a processor with [`sxml_processor_create`](/reference/c/processor#sxml_processor_create). Parse XML with [`sxml_processor_parse_document`](/reference/c/processor#sxml_processor_parse_document), compile once with [`sxml_xpath_expression_create`](/reference/c/xpath#sxml_xpath_expression_create), and pass a dynamic context to [`sxml_xpath_expression_evaluate`](/reference/c/xpath#sxml_xpath_expression_evaluate). This example counts the selected nodes using [`sxml_sequence_count`](/reference/c/xdm#sxml_sequence_count).

```c
#include <inttypes.h>
#include <stdio.h>

#include "sxml/xpath.h"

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

## Ownership and call boundaries

Record which handles are owned, borrowed for a call, or borrowed until an owner changes state. On failure unwind allocations acquired so far in reverse order. A value from one processor cannot serve as a variable, focus, or schema type in another. Maintain each processor and compiled program on its owning thread per the header contracts. Use native concurrency around separate processor instances and host state whose thread policy you control.
