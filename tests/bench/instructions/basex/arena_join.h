#pragma once

#include "../bench.h"

typedef struct arena_join arena_join;

typedef enum arena_join_mode {
    SXML_ARENA_JOIN_FRESH,
    SXML_ARENA_JOIN_REUSE,
    SXML_ARENA_JOIN_PROJECT,
    SXML_ARENA_GROUP_COUNTS,
    SXML_ARENA_GROUP_ITEMS,
    SXML_ARENA_EXTRACT_LATE,
    SXML_ARENA_EXTRACT_EAGER,
} arena_join_mode;

arena_join *sxml_arena_join_create(bench *run, sxml_sequence document);
void sxml_arena_join_destroy(arena_join *join);
sxml_sequence sxml_arena_join_evaluate(arena_join *join, arena_join_mode mode);
