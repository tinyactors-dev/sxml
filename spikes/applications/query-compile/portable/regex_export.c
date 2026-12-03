/* Build-time access to the immutable instruction graph produced by SXML.
   Compile the existing regex translation unit here so private instructions
   stay private to the compiler bridge. Generated libraries use scalar tables. */
#include "regex.c"
#include <stdio.h>

static const char *operation_name(sxml_regex_operation op) {
    switch (op) {
#define OP(n) case SXML_REGEX_OPERATION_##n: return #n
        OP(CODEPOINT); OP(CLASS); OP(ANY); OP(ANY_BUT_NEWLINE);
        OP(SPLIT_NEXT_FIRST); OP(SPLIT_TARGET_FIRST); OP(JUMP);
        OP(SAVE); OP(CHECK_PROGRESS); OP(STRING_START); OP(STRING_END);
        OP(LINE_START); OP(LINE_END); OP(WORD_BOUNDARY); OP(NOT_WORD_BOUNDARY);
        OP(REPEAT_CHARACTER); OP(MATCH); OP(BACK_REFERENCE);
        OP(POSITIVE_LOOK_START); OP(NEGATIVE_LOOK_START); OP(LOOK_END); OP(STEP_BACK);
        OP(COUNTED_LOOP_START); OP(COUNTED_LOOP_CHOOSE); OP(COUNTED_LOOP_BODY); OP(COUNTED_LOOP_END);
#undef OP
        default: return NULL;
    }
}

/* Coalesce Unicode scalars with the same membership, including subtraction,
   complements, block/category escapes and case variants from SXML's tables. */
static void ranges(const sxml_regex *regex, uint32_t index, bool word) {
    bool previous = false;
    putchar('[');
    for (uint32_t cp = 0; cp <= 0x10ffff; ++cp) {
        bool member = word ? sxml_regex_is_word_character(cp)
                           : sxml_regex_class_contains(regex, index, cp);
        if (member != previous) {
            printf("%u,", cp);
            previous = member;
        }
    }
    /* End sentinel, also terminates the last member interval if it was open. */
    fputs("1114112]", stdout);
}

int export_regex(sxml_byte_view pattern, sxml_byte_view options) {
    sxml_error_record error = {0};
    sxml_regex_flags_request flags = {.error_record = &error};
    sxml_regex_configuration config = {.error_record = &error};
    if (sxml_string_from_utf8(pattern, &config.regex_text) != SXML_STATUS_OK ||
        sxml_string_from_utf8(options, &flags.flags_text) != SXML_STATUS_OK) return 1;
    sxml_status status = sxml_regex_parse_flags(&flags, &config.flags);
    sxml_regex *regex = NULL;
    if (status == SXML_STATUS_OK)
        status = sxml_regex_create(sxml_default_allocator(), &config, &regex);
    if (status == SXML_STATUS_DYNAMIC_ERROR) {
        printf("{\"error\":\"%.*s\"}\n", (int)error.code.local_name.byte_count, error.code.local_name.bytes);
        return 0;
    }
    if (status != SXML_STATUS_OK) return 1;
    bool word = false, back_reference = false;
    for (uint32_t i = 0; i < regex->instruction_count; ++i) {
        const sxml_regex_operation op = regex->instructions[i].operation;
        if (!operation_name(op)) {
            puts("null"); sxml_regex_destroy(regex); return 0;
        }
        back_reference |= op == SXML_REGEX_OPERATION_BACK_REFERENCE;
        word |= op == SXML_REGEX_OPERATION_WORD_BOUNDARY || op == SXML_REGEX_OPERATION_NOT_WORD_BOUNDARY;
    }
    fputs("{\"program\":[", stdout);
    for (uint32_t i = 0; i < regex->instruction_count; ++i) {
        const sxml_regex_instruction ins = regex->instructions[i];
        printf("%s[\"%s\",%u]", i ? "," : "", operation_name(ins.operation), ins.operand);
    }
    fputs("],\"classes\":[", stdout);
    for (uint32_t i = 0; i < regex->class_count; ++i) {
        if (i) putchar(',');
        ranges(regex, i, false);
    }
    fputs("],\"word\":", stdout);
    if (word) ranges(regex, 0, true); else fputs("[]", stdout);
    fputs(",\"loops\":[", stdout);
    for (uint32_t i = 0; i < regex->counted_loop_count; ++i) {
        const sxml_regex_counted_loop *loop = &regex->counted_loops[i];
        printf("%s[%u,%u,%u,%u,%u,%u]", i ? "," : "", loop->minimum_count,
               loop->maximum_count, (unsigned)loop->is_unbounded, (unsigned)loop->is_reluctant,
               loop->counter_slot, loop->progress_slot);
    }
    fputs("],\"variants\":[", stdout);
    if (back_reference && regex->flags.is_case_insensitive) {
        bool first = true;
        for (uint32_t cp = 0; cp <= 0x10ffff; ++cp) {
            sxml_regex_case_variants variants;
            sxml_regex_find_case_variants(cp, &variants);
            if (variants.codepoint_count <= 1) continue;
            printf("%s[%u", first ? "" : ",", cp);
            first = false;
            for (size_t i = 1; i < variants.codepoint_count; ++i)
                printf(",%u", variants.codepoints[i]);
            putchar(']');
        }
    }
    putchar(']');
    printf(",\"slots\":%u,\"steps\":%u,\"names\":[",regex->slot_count,(unsigned)SXML_REGEX_DEFAULT_MAXIMUM_STEP_COUNT);
    for (uint32_t i=1;i<=regex->group_count;++i) {
        sxml_byte_view name=sxml_regex_group_name(regex,i);
        if (i>1) putchar(',');
        putchar('"');
        for (size_t j=0;j<name.byte_count;++j) printf("%02x",name.bytes[j]);
        putchar('"');
    }
    fputs("],\"parents\":[", stdout);
    for (uint32_t i = 1; i <= regex->group_count; ++i)
        printf("%s%u", i > 1 ? "," : "", sxml_regex_group_parent(regex, i));
    fputs("],\"lookahead\":[", stdout);
    for (uint32_t i = 1; i <= regex->group_count; ++i)
        printf("%s%u", i > 1 ? "," : "", (unsigned)sxml_regex_group_is_in_lookahead(regex, i));
    puts("]}"); sxml_regex_destroy(regex);
    return 0;
}
