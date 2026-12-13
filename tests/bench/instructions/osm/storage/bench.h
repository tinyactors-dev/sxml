#ifndef OSM_BENCH_H
#define OSM_BENCH_H
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

_Noreturn static void fail(const char *message) {
    (void)fprintf(stderr, "%s\n", message);
    exit(EXIT_FAILURE);
}

static uint64_t now_ns(void) {
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) fail("clock_gettime");
    return (uint64_t)value.tv_sec * UINT64_C(1000000000) + (uint64_t)value.tv_nsec;
}

/* One timing: the workload, its phase, the run (negative for warm-up runs)
   and the nanoseconds it took. */
typedef struct bench_sample {
    const char *name;
    const char *phase;
    int run;
    uint64_t elapsed_nanoseconds;
} bench_sample;

static void sample(bench_sample timing) {
    (void)printf("%s\t%s\t%d\t%" PRIu64 "\n", timing.name, timing.phase, timing.run,
                 timing.elapsed_nanoseconds);
    (void)fflush(stdout);
}

/* The decimal int in text; fails unless all of text is one. */
static inline int count_argument(const char *text) {
    char *end = NULL;
    errno = 0;
    const long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE || value < INT_MIN || value > INT_MAX) {
        fail("Expected an integer count");
    }
    return (int)value;
}

static inline void sample_memory(const char *phase) {
    if (getenv("OSM_BENCH_MEMORY") == NULL) return;
    FILE *status = fopen("/proc/self/status", "r");
    if (status == NULL) fail("/proc/self/status");
    char line[256];
    unsigned long peak = 0;
    while (fgets(line, sizeof line, status) != NULL) {
        if (sscanf(line, "VmHWM: %lu", &peak) == 1) break;
    }
    (void)fclose(status);
    if (peak == 0) fail("Could not read VmHWM");
    (void)printf("memory\t%s\t0\t%lu\n", phase, peak);
    (void)fflush(stdout);
}
#endif
