#include "h2.h"
#include <assert.h>

static unsigned seen;
void h2_on_frame(void *host, const struct h2_frame *f, const uint8_t *p, enum h2_status s) {
    assert(host == &seen && s == H2_OK);
    if (!seen) assert(f->type == 4 && f->length == 0);
    else assert(f->type == 6 && f->length == 8 && p[0] == 1 && p[7] == 8);
    ++seen;
}
int main(void) {
    uint8_t workspace[16384];
    struct h2_reader r;
    const uint8_t input[] = {0,0,0,4,0,0,0,0,0, 0,0,8,6,0,0,0,0,0, 1,2,3,4,5,6,7,8};
    for (size_t split=0; split <= sizeof(input); ++split) {
        seen = 0;
        assert(h2_init(&r, H2_SERVER, &seen, workspace, sizeof(workspace)) == H2_OK);
        assert(h2_feed(&r, input, split) == H2_OK);
        assert(h2_feed(&r, input+split, sizeof(input)-split) == H2_OK);
        assert(h2_finish(&r) == H2_OK && seen == 2);
    }
    assert(h2_init(&r, H2_SERVER, &seen, workspace, sizeof(workspace)) == H2_OK);
    assert(h2_feed(&r, input, 8) == H2_OK);
    assert(h2_finish(&r) == H2_TRUNCATED);
    struct h2_setting s;
    const uint8_t raw[] = {0xee,0xee,0xff,0xff,0xff,0xff};
    assert(h2_read_setting(raw, sizeof(raw), &s) && s.id == 0xeeee && s.value == UINT32_MAX);
    return 0;
}
