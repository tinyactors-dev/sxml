#include "dwarf.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define API(name) exports_examples_debuginfo_api_##name
#define U "%" PRIu64
static uint8_t *parts[4];
static size_t sizes[4];
static bool short_read;
static uint64_t string_base;
void *boundary_alloc(size_t n) { return malloc(n); }
void boundary_free(void *p) { free(p); }
void examples_debuginfo_sections_size(uint32_t object, uint8_t part, examples_debuginfo_sections_position_t *pos) {
    if (object != 1 || part >= 4) abort();
    uint64_t size = sizes[part] + (part == 2 ? string_base : 0);
    pos->low = (uint32_t)size;
    pos->high = (uint32_t)(size >> 32);
}
void examples_debuginfo_sections_read_at(uint32_t object, uint8_t part, examples_debuginfo_sections_position_t *pos, uint32_t n, dwarf_list_u8_t *out) {
    uint64_t off = ((uint64_t)pos->high << 32) | pos->low;
    if (part == 2) off -= string_base;
    if (object != 1 || part >= 4 || off > sizes[part] || n > sizes[part]-off) abort();
    out->len = short_read ? 0 : n;
    out->ptr = boundary_alloc(out->len);
    if (out->len) memcpy(out->ptr, parts[part]+off, n);
}
static void print_event(API(event_t) e) {
    switch (e.tag) {
    case EXPORTS_EXAMPLES_DEBUGINFO_API_EVENT_START_UNIT: {
        API(unit_t) u = e.val.start_unit;
        printf("unit " U " " U " " U " %u %u\n",u.offset,u.end,u.abbrev_offset,u.offset_size,u.address_size);
        break;
    }
    case EXPORTS_EXAMPLES_DEBUGINFO_API_EVENT_START_ENTRY: {
        API(entry_t) d = e.val.start_entry;
        printf("entry " U " " U " " U " %u\n",d.offset,d.code,d.tag,(unsigned)d.children);
        break;
    }
    case EXPORTS_EXAMPLES_DEBUGINFO_API_EVENT_ATTR: {
        API(attribute_t) a = e.val.attr;
        API(value_t) v = a.data;
        printf("attr " U " " U " %u ",a.name,a.form,v.tag);
        switch (v.tag) {
        case 0: printf(U,v.val.unsigned_); break;
        case 1: printf("%" PRId64,v.val.signed_); break;
        case 2: printf(U,v.val.address); break;
        case 3: printf(U,v.val.unit_ref); break;
        case 4: printf(U,v.val.section_offset); break;
        case 5: printf("%u",(unsigned)v.val.flag); break;
        case 6: case 7: {
            API(span_t) s = v.tag == 6 ? v.val.text : v.val.block;
            printf("%u " U " " U,s.part,s.offset,s.length);
            break;
        }
        default: abort();
        }
        putchar('\n');
        break;
    }
    case EXPORTS_EXAMPLES_DEBUGINFO_API_EVENT_END_CHILDREN: puts("end_children"); break;
    case EXPORTS_EXAMPLES_DEBUGINFO_API_EVENT_END_UNIT: puts("end_unit"); break;
    default: abort();
    }
}
int main(int argc, char **argv) {
    if (argc != 7) return 2;
    if (getenv("DWARF_STRING_BASE")) string_base = strtoull(getenv("DWARF_STRING_BASE"),NULL,10);
    short_read = !strcmp(argv[2],"short");
    for (unsigned i=0; i<4; i++) {
        FILE *f = fopen(argv[i+3],"rb");
        if (!f || fseek(f,0,SEEK_END)) return 3;
        long len = ftell(f);
        if (len < 0 || fseek(f,0,SEEK_SET)) return 3;
        sizes[i] = (size_t)len;
        parts[i] = malloc(sizes[i]+1);
        if (!parts[i] || fread(parts[i],1,sizes[i],f) != sizes[i]) return 3;
        fclose(f);
    }
    const char *reasons[] = {"truncated","bad_length","unsupported_unit","bad_abbrev","unknown_code",
        "unsupported_form","bad_tree","overflow","unterminated","host_read","bad_value"};
    API(own_reader_t) handle = API(constructor_reader)(1,!strcmp(argv[1],"big"));
    API(reader_t) *r = API(reader_rep)(handle);
    API(option_event_t) opt;
    API(diagnostic_t) err;
    for (;;) {
        if (!API(method_reader_next)(r,&opt,&err)) {
            printf("error %u " U " %s\n",err.part,err.offset,reasons[err.why]);
            API(diagnostic_t) again;
            if (API(method_reader_next)(r,&opt,&again) || again.why != err.why ||
                again.offset != err.offset || again.part != err.part) abort();
            break;
        }
        if (!opt.is_some) {
            if (!API(method_reader_next)(r,&opt,&err) || opt.is_some) abort();
            puts("done");
            break;
        }
        print_event(opt.val);
    }
    API(reader_drop_own)(handle);
    for (unsigned i=0; i<4; i++) free(parts[i]);
}
