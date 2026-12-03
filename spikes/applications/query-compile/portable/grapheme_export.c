/* Evaluate the private UAX #29 rules at build time. The artifact gets only
   reachable transitions and the Unicode property runs for classifying input. */
#include "unicode.c"
#include <stdio.h>

static bool same_state(grapheme_state a, grapheme_state b) {
    return a.previous_break == b.previous_break &&
           a.regional_indicator_count == b.regional_indicator_count &&
           a.emoji_progress == b.emoji_progress && a.conjunct_progress == b.conjunct_progress;
}

int export_graphemes(void) {
    sxml_unicode_grapheme_properties classes[256];
    unsigned ids[256] = {0};
    unsigned class_count = 0;
    for (size_t i = 0; i < sxml_unicode_grapheme_run_count; ++i) {
        uint32_t run = sxml_unicode_grapheme_runs[i];
        unsigned packed = run & 255;
        if (!ids[packed]) {
            sxml_unicode_get_grapheme_properties(run >> 8, &classes[class_count]);
            ids[packed] = ++class_count;
        }
    }
    printf("%u\n", class_count);
    for (size_t i = 0; i < sxml_unicode_grapheme_run_count; ++i) {
        uint32_t run = sxml_unicode_grapheme_runs[i];
        printf("%u ", (run & ~255U) | (ids[run & 255] - 1));
    }
    putchar('\n');
    /* GB12 and GB13 observe only the parity of the regional indicator run.
       State zero denotes the start of input and stays distinct. */
    grapheme_state states[1 + 16 * 2 * 3 * 3] = {0};
    unsigned state_count = 1;
    for (unsigned i = 0; i < state_count; ++i) {
        for (unsigned j = 0; j < class_count; ++j) {
            bool boundary = i && is_boundary(&states[i], classes[j]);
            grapheme_state next = boundary ? (grapheme_state){0} : states[i];
            advance_state(&next, classes[j]);
            next.regional_indicator_count %= 2;
            unsigned target = 1;
            while (target < state_count && !same_state(states[target], next)) ++target;
            if (target == state_count) {
                if (state_count == sizeof(states)/sizeof(*states)) return 1;
                states[state_count++] = next;
            }
            printf("%u ", target * 2 + (unsigned)boundary);
        }
    }
    putchar('\n');
    return 0;
}
