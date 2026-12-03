#ifndef OSM_BENCH_H
#define OSM_BENCH_H
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void fail(const char *message) {
    fprintf(stderr, "%s\n", message);
    exit(EXIT_FAILURE);
}

static uint64_t now_ns(void) {
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) fail("clock_gettime");
    return (uint64_t)value.tv_sec * UINT64_C(1000000000) + (uint64_t)value.tv_nsec;
}

static void sample(const char *name, const char *phase, int run, uint64_t elapsed) {
    printf("%s\t%s\t%d\t%" PRIu64 "\n", name, phase, run, elapsed);
    fflush(stdout);
}
#endif
