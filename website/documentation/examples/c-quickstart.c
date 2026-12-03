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
