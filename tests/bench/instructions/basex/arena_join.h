#pragma once

#include "sxml_host.h"

typedef struct arena_join arena_join;

typedef enum arena_join_mode {
    ARENA_JOIN_FRESH,
    ARENA_JOIN_REUSE,
    ARENA_JOIN_PROJECT,
    ARENA_GROUP_COUNTS,
    ARENA_GROUP_ITEMS,
    ARENA_EXTRACT_LATE,
    ARENA_EXTRACT_EAGER,
} arena_join_mode;

arena_join *arena_join_create(const sxml_host_value *document);
void arena_join_destroy(arena_join *join);
sxml_host_value *arena_join_evaluate(arena_join *join, arena_join_mode mode);
