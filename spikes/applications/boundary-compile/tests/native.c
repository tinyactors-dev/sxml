#include "argv.h"
#include "links.h"
#include "htwo.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static size_t live;
void *boundary_alloc(size_t n) { void *p = malloc(n); assert(p); ++live; return p; }
void boundary_free(void *p) { if (p) { assert(live); --live; free(p); } }

int main(void) {
    argv_string_t input[] = {{(uint8_t*)"-v",2},{(uint8_t*)"--jobs=04",9},{(uint8_t*)"",0}};
    argv_list_string_t words = {input,3};
    exports_examples_argv_api_options_t opt;
    exports_examples_argv_api_diagnostic_t err;
    assert(exports_examples_argv_api_parse(&words,&opt,&err));
    assert(opt.verbose && opt.jobs == 4 && opt.files.len == 1 && opt.files.ptr[0] == 3);
    exports_examples_argv_api_options_free(&opt);
    input[1].ptr = (uint8_t*)"--jobs=65";
    assert(!exports_examples_argv_api_parse(&words,&opt,&err) && err.word == 2 && err.offset == 7);
    assert(live == 0);

    uint8_t label[] = "/ok";
    links_string_t key = {label,3}, source = {(uint8_t*)"/",1}, miss = {(uint8_t*)"/unknown",8};
    links_list_string_t keys = {&key,1};
    exports_examples_links_api_own_checker_t owner = exports_examples_links_api_constructor_checker(&keys);
    label[1] = 'x'; /* The instance took an independent copy. */
    key.ptr = (uint8_t*)"/ok";
    exports_examples_links_api_link_t records[] = {{1,key,key},{2,miss,miss}};
    exports_examples_links_api_list_link_t links = {records,2};
    exports_examples_links_api_list_missing_t result;
    exports_examples_links_api_method_checker_check_page(exports_examples_links_api_checker_rep(owner),&source,&links,&result);
    assert(result.len == 1 && result.ptr[0].ordinal == 2);
    exports_examples_links_api_checker_drop_own(owner);
    assert(memcmp(result.ptr[0].target.ptr,"/unknown",8) == 0);
    exports_examples_links_api_list_missing_free(&result);
    assert(live == 0);

    uint8_t bytes[] = {0,0,0,4,0,0,0,0,0, 0,0,0,6,0,0,0,0,0};
    for (size_t split=0; split<=9; ++split) {
        exports_examples_wire_api_own_parser_t h = exports_examples_wire_api_constructor_parser(EXPORTS_EXAMPLES_WIRE_API_PEER_SERVER);
        exports_examples_wire_api_parser_t *p = exports_examples_wire_api_parser_rep(h);
        htwo_list_u8_t first={bytes,split}, second={bytes+split,sizeof(bytes)-split};
        exports_examples_wire_api_batch_t x,y;
        exports_examples_wire_api_method_parser_feed(p,&first,&x);
        exports_examples_wire_api_method_parser_feed(p,&second,&y);
        assert(x.frames.len + y.frames.len == 1 && y.offset == 9 && y.status == EXPORTS_EXAMPLES_WIRE_API_STATUS_FRAME_SIZE_ERROR);
        exports_examples_wire_api_batch_free(&x); exports_examples_wire_api_batch_free(&y);
        exports_examples_wire_api_parser_drop_own(h);
        assert(live == 0);
    }
    return 0;
}
