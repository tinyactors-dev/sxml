#include "app.h"
#include <assert.h>
#include <stdint.h>

static unsigned stored, failure;

uint32_t app_map_store(uint32_t *words, uint32_t capacity, uint32_t entries) {
    if (failure == 1) return capacity;
    if (failure == 2) { words[1] = 117; return 0; }
    uint32_t next = words[0], count = words[entries];
    assert(count < capacity-next);
    words[0] += count+1;
    words[next] = count;
    for (uint32_t i=0; i<count; ++i) words[next+i+1] = words[entries+count-i];
    ++stored;
    return next;
}

int main(void) {
    uint32_t words[65536];
    assert(app_init(words,65536));
    assert(app_run(words,65536,7)==26 && !words[1]);
    assert(stored>=3);
    for (failure=1;failure<=2;++failure) {
        assert(app_init(words,65536));
        app_run(words,65536,7);
        assert(words[1]==(failure==1 ? 1u : 117u));
    }
}
