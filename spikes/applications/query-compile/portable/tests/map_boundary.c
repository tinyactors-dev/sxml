#include "app.h"
#include <assert.h>

static uint32_t table, published;
#if MAP_HOST
uint32_t app_map_entries(uint32_t *p, uint32_t capacity, uint32_t handle) {
    assert(p[0] <= capacity && handle == 77);
    return table;
}
uint32_t app_map_create(uint32_t *p, uint32_t capacity, uint32_t entries) {
    assert(p[0] <= capacity);
    published = entries;
    return 99;
}
#endif

int main(void) {
    uint32_t w[8192];
    table = app_init(w,8192);
    assert(table);
    w[0] = table + 1;
    w[table] = 0;
    uint32_t result = app_run(w,8192,MAP_HOST ? 77 : table);
    assert(!w[1]);
    if (MAP_HOST) assert(result == 99);
    uint32_t entries = MAP_HOST ? published : result;
    assert(w[entries] == 1);
    uint32_t pair = w[entries+1], key = w[pair], values = w[pair+1];
    assert(w[key] == 5 && w[key+1] == 'a' && w[key+5] == 'd');
    assert(w[values] == 2 && w[values+1] == 0 && w[values+2] == 9);
}
