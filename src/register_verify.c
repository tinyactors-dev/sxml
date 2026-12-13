/* A register is usable at a program point only if every path that reaches
   it initializes it. Cursors and the output buffer obey the same rule.
   A new row invalidates the borrowed values and predicates of its predecessor. */
#include "register_plan_internal.h"
#include "operator_internal.h"

enum {
    SXML_FACT_TEXT_MASK = (1U << SXML_REGISTER_MAX_TEXT) - 1U,
    SXML_FACT_PATH = 1U << SXML_REGISTER_MAX_TEXT,
    SXML_FACT_BUFFER = SXML_FACT_PATH << 1,
    SXML_FACT_ROW = SXML_FACT_BUFFER << 1,
    SXML_FACT_PREDICATE = SXML_FACT_ROW << 1,
    SXML_FACT_HASH = SXML_FACT_PREDICATE << 1,
    SXML_FACT_SORTED = SXML_FACT_HASH << 1,
    SXML_FACT_REDUCTION = SXML_FACT_SORTED << 1,
    SXML_FACT_VALUE_CURSOR = SXML_FACT_REDUCTION << 1,
    SXML_FACT_VALUE = SXML_FACT_VALUE_CURSOR << 1,
    SXML_FACT_INTEGER = SXML_FACT_VALUE << 1,
    SXML_FACT_INNER_PATH = SXML_FACT_INTEGER << 1,
    SXML_FACT_INNER_ROW = SXML_FACT_INNER_PATH << 1,
};

typedef struct {
    unsigned initialized;
    bool reachable;
} register_facts;

static bool include_edge(register_facts *target, unsigned facts) {
    const unsigned shared = target->reachable ? target->initialized & facts : facts;
    const bool changed = !target->reachable || shared != target->initialized;
    *target = (register_facts){.initialized = shared, .reachable = true};
    return changed;
}

bool sxml_register_plan_verify(const sxml_register_plan *plan) {
    if (plan->reduction == SXML_REGISTER_FILTERED_PREFIX) {
        if (plan->path.input.atom_kind != SXML_IR_ATOM_KIND_SLOT || plan->path.count != 1 ||
            plan->path.steps[0].axis != SXML_AXIS_CHILD || plan->path.steps[0].name.index == 0 ||
            plan->indexed_element.index == 0 || plan->continuation.value != 0 ||
            plan->result_slot.value != 0 || plan->minimum == 0 ||
            plan->minimum > SXML_REGISTER_MAX_WITNESS_PREFIX ||
            plan->field_count == 0 || plan->field_count > SXML_REGISTER_MAX_TEXT ||
            plan->field_count != plan->part_count || plan->instruction_count != 1 ||
            plan->instructions[0].opcode != SXML_REGISTER_CHILD_WITNESS_PREFIX) {
            return false;
        }
        for (uint8_t field = 0; field < plan->field_count; ++field) {
            if (plan->fields[field].attribute.index == 0 || plan->fields[field].child.index != 0 ||
                plan->parts[field].reads_register) {
                return false;
            }
        }
        return true;
    }
    if (plan->reduction == SXML_REGISTER_CHILD_COUNT_REPORT) {
        if (plan->continuation.value != 0 || plan->result_slot.value != 0 ||
            plan->path.input.atom_kind != SXML_IR_ATOM_KIND_SLOT || plan->path.count != 0 ||
            plan->field_count < 2 || plan->field_count > SXML_REGISTER_MAX_TEXT ||
            plan->field_count != plan->part_count || plan->instruction_count != 1 ||
            plan->instructions[0].opcode != SXML_REGISTER_REPORT_CHILD_COUNTS) {
            return false;
        }
        for (uint8_t field = 0; field < plan->field_count; ++field) {
            if (plan->fields[field].child.index == 0 || plan->parts[field].reads_register) {
                return false;
            }
        }
        return true;
    }
    if (plan->scalar_body.value != 0) {
        return plan->reduction == SXML_REGISTER_SUM &&
               (plan->result_slot.value != 0) == (plan->continuation.value != 0) &&
               plan->scalar_focus.context_value.value != 0 && plan->scalar_focus.context_size.value == 0 &&
               plan->input_rows.atom_kind != SXML_IR_ATOM_KIND_NONE &&
               plan->path.count == 0 && plan->instruction_count == 1 &&
               plan->instructions[0].opcode == SXML_REGISTER_SUM_POLYNOMIAL;
    }
    if (plan->reduction == SXML_REGISTER_STRING_LENGTH ||
        plan->reduction == SXML_REGISTER_STRING_CONTAINS) {
        const bool is_length = plan->reduction == SXML_REGISTER_STRING_LENGTH;
        return plan->result_slot.value == 0 && plan->continuation.value == 0 &&
               plan->input_rows.atom_kind != SXML_IR_ATOM_KIND_NONE &&
               plan->path.count == 0 && plan->instruction_count == 1 &&
               plan->instructions[0].opcode == (is_length ? SXML_REGISTER_READ_STRING_LENGTH
                                                         : SXML_REGISTER_TEST_STRING_CONTAINS) &&
               (is_length || plan->indexed_value.byte_count <= SXML_ARENA_TEXT_NEEDLE_CAPACITY);
    }
    if (plan->cardinality_source != SXML_REGISTER_CARDINALITY_NONE) {
        return (plan->result_slot.value != 0) == (plan->continuation.value != 0) &&
               plan->reduction <= SXML_REGISTER_EMPTY &&
               plan->cardinality_source <= SXML_REGISTER_CARDINALITY_LOOKUP_ITEMS &&
               plan->input_rows.atom_kind != SXML_IR_ATOM_KIND_NONE &&
               plan->path.count == 0 && plan->instruction_count == 1 &&
               plan->instructions[0].opcode == SXML_REGISTER_COUNT_COLLECTION;
    }
    if (plan->reduction == SXML_REGISTER_APPEND_MAP) {
        return (plan->result_slot.value != 0) == (plan->continuation.value != 0) &&
               plan->input_rows.atom_kind != SXML_IR_ATOM_KIND_NONE &&
               plan->base_map.atom_kind != SXML_IR_ATOM_KIND_NONE &&
               (!plan->may_consume_base || plan->base_map.atom_kind == SXML_IR_ATOM_KIND_SLOT) &&
               plan->path.count == 0 && plan->instruction_count == 1 &&
               plan->instructions[0].opcode == SXML_REGISTER_APPEND_MAP_KEYS;
    }
    const bool is_integer_sum = plan->reduction == SXML_REGISTER_SUM;
    const bool is_distinct = plan->reduction == SXML_REGISTER_DISTINCT;
    const bool is_join_total = plan->reduction == SXML_REGISTER_COUNT &&
        plan->instructions[0].opcode == SXML_REGISTER_BUILD_JOIN_COUNTS;
    if ((plan->result_slot.value != 0) != (plan->continuation.value != 0) ||
        (!is_integer_sum && !is_distinct && !is_join_total && plan->continuation.value != 0) ||
        (is_distinct ? plan->path.count != 0 || plan->input_rows.atom_kind == SXML_IR_ATOM_KIND_NONE ||
                       plan->indexed_array.atom_kind == SXML_IR_ATOM_KIND_NONE
                     : is_integer_sum
                       ? (plan->path.count == 0) == (plan->input_rows.atom_kind == SXML_IR_ATOM_KIND_NONE)
                       : plan->path.count == 0) ||
        plan->path.count > SXML_FORWARD_PATH_MAX_STEPS ||
        plan->inner_path.count > SXML_FORWARD_PATH_MAX_STEPS ||
        plan->field_count > SXML_REGISTER_MAX_TEXT ||
        plan->part_count > SXML_REGISTER_MAX_PARTS ||
        plan->instruction_count == 0 || plan->instruction_count > SXML_REGISTER_MAX_INSTRUCTIONS) {
        return false;
    }
    unsigned output_reads = SXML_FACT_BUFFER;
    for (uint8_t index = 0; index < plan->part_count; index += 1) {
        const sxml_register_part part = plan->parts[index];
        if (part.reads_register) {
            if (part.text_register >= SXML_REGISTER_MAX_TEXT) {
                return false;
            }
            output_reads |= 1U << part.text_register;
        }
    }

    register_facts incoming[SXML_REGISTER_MAX_INSTRUCTIONS] = {{.reachable = true}};
    bool changed;
    bool has_finish = false;
    do {
        changed = false;
        for (uint8_t program_counter = 0; program_counter < plan->instruction_count; ++program_counter) {
            if (!incoming[program_counter].reachable) {
                continue;
            }
            const sxml_register_instruction instruction = plan->instructions[program_counter];
            if (instruction.row >= SXML_REGISTER_ROW_COUNT || (instruction.row != 0 && plan->inner_path.count == 0)) {
                return false;
            }
            const unsigned row = instruction.row == 0 ? SXML_FACT_ROW : SXML_FACT_INNER_ROW;
            const bool uses_values = instruction.opcode >= SXML_REGISTER_OPEN_VALUES &&
                                     instruction.opcode <= SXML_REGISTER_AFFINE_SUM;
            const bool uses_array = instruction.opcode >= SXML_REGISTER_OPEN_DISTINCT &&
                                    instruction.opcode <= SXML_REGISTER_FINISH_DISTINCT;
            if (is_distinct != uses_array) {
                return false;
            }
            if (is_integer_sum != uses_values && instruction.opcode != SXML_REGISTER_OPEN_REDUCTION &&
                instruction.opcode != SXML_REGISTER_FINISH_REDUCTION) {
                return false;
            }
            unsigned facts = incoming[program_counter].initialized;
            unsigned reads = 0;
            uint8_t target = program_counter + 1;
            uint8_t branch = 0;
            unsigned branch_facts = 0;
            bool has_branch = false;
            switch (instruction.opcode) {
            case SXML_REGISTER_OPEN_DISTINCT:
                if (program_counter != 0) {
                    return false;
                }
                facts |= SXML_FACT_VALUE_CURSOR | SXML_FACT_HASH;
                break;
            case SXML_REGISTER_NEXT_INDEX:
                reads = SXML_FACT_VALUE_CURSOR;
                facts &= ~(unsigned)(SXML_FACT_ROW | SXML_FACT_VALUE);
                branch = instruction.target;
                branch_facts = facts;
                has_branch = true;
                facts |= row;
                break;
            case SXML_REGISTER_NEXT_MEMBER:
                reads = row;
                facts &= ~(unsigned)SXML_FACT_VALUE;
                branch = instruction.target;
                branch_facts = facts;
                has_branch = true;
                facts |= SXML_FACT_VALUE;
                break;
            case SXML_REGISTER_ADD_DISTINCT:
                reads = SXML_FACT_VALUE | SXML_FACT_HASH;
                target = instruction.target;
                break;
            case SXML_REGISTER_FINISH_DISTINCT:
                if ((facts & SXML_FACT_HASH) == 0) {
                    return false;
                }
                has_finish = true;
                continue;
            case SXML_REGISTER_OPEN_VALUES:
                facts &= ~(unsigned)(SXML_FACT_VALUE | SXML_FACT_INTEGER);
                facts |= SXML_FACT_VALUE_CURSOR;
                break;
            case SXML_REGISTER_NEXT_VALUE:
                reads = SXML_FACT_VALUE_CURSOR;
                facts &= ~(unsigned)(SXML_FACT_VALUE | SXML_FACT_INTEGER);
                branch = instruction.target;
                branch_facts = facts;
                has_branch = true;
                facts |= SXML_FACT_VALUE;
                break;
            case SXML_REGISTER_INTEGER_BINARY:
                if (plan->path.count != 0 || instruction.operand > SXML_ARITHMETIC_OPERATOR_MODULO ||
                    instruction.operand == SXML_ARITHMETIC_OPERATOR_DIVIDE ||
                    instruction.target > 2 || (instruction.target == 2) != (plan->integer_operand.atom_kind == SXML_IR_ATOM_KIND_NONE)) {
                    return false;
                }
                reads = SXML_FACT_VALUE;
                facts |= SXML_FACT_INTEGER;
                break;
            case SXML_REGISTER_CAST_INTEGER:
                reads = SXML_FACT_VALUE;
                facts |= SXML_FACT_INTEGER;
                break;
            case SXML_REGISTER_ADD_INTEGER:
                reads = SXML_FACT_INTEGER | SXML_FACT_REDUCTION;
                target = instruction.target;
                break;
            case SXML_REGISTER_AFFINE_SUM: {
                if (plan->path.count != 0 || instruction.operand >= plan->instruction_count) {
                    return false;
                }
                const sxml_register_instruction projection = plan->instructions[instruction.operand];
                if (projection.opcode != SXML_REGISTER_INTEGER_BINARY || projection.target > 2 ||
                    (projection.operand != SXML_ARITHMETIC_OPERATOR_ADD &&
                     projection.operand != SXML_ARITHMETIC_OPERATOR_SUBTRACT &&
                     (projection.operand != SXML_ARITHMETIC_OPERATOR_MULTIPLY || projection.target == 2))) {
                    return false;
                }
                reads = SXML_FACT_VALUE_CURSOR | SXML_FACT_REDUCTION;
                branch = instruction.target;
                branch_facts = facts;
                has_branch = true;
                break;
            }
            case SXML_REGISTER_BUILD_JOIN_COUNTS:
                if (program_counter != 0 || (facts & (SXML_FACT_HASH | SXML_FACT_PATH)) != 0 || plan->inner_path.count != 0 ||
                    plan->input_rows.atom_kind != SXML_IR_ATOM_KIND_SLOT ||
                    plan->group_key.child.index == 0 || plan->group_key.attribute.index == 0 ||
                    instruction.operand >= plan->field_count || plan->fields[instruction.operand].child.index != 0 ||
                    plan->fields[instruction.operand].attribute.index == 0 || instruction.target != 0 || instruction.row != 0) {
                    return false;
                }
                facts |= SXML_FACT_HASH | SXML_FACT_PATH;
                break;
            case SXML_REGISTER_OPEN_PATH:
                if (plan->instructions[0].opcode == SXML_REGISTER_BUILD_JOIN_COUNTS ||
                    instruction.operand >= SXML_REGISTER_CURSOR_COUNT || (instruction.operand != 0 && plan->inner_path.count == 0)) {
                    return false;
                }
                if (instruction.operand == 0) {
                    facts |= SXML_FACT_PATH;
                } else {
                    reads = row;
                    facts |= SXML_FACT_INNER_PATH;
                }
                break;
            case SXML_REGISTER_OPEN_TEXT:
                if ((facts & SXML_FACT_BUFFER) != 0) {
                    return false;
                }
                facts |= SXML_FACT_BUFFER;
                break;
            case SXML_REGISTER_NEXT:
                if (instruction.operand >= SXML_REGISTER_CURSOR_COUNT) {
                    return false;
                }
                reads = instruction.operand == 0 ? SXML_FACT_PATH : SXML_FACT_INNER_PATH;
                facts &= ~(SXML_FACT_TEXT_MASK | row | SXML_FACT_PREDICATE);
                branch = instruction.target;
                branch_facts = facts;
                has_branch = true;
                facts |= row;
                break;
            case SXML_REGISTER_OPEN_REDUCTION:
                facts |= SXML_FACT_REDUCTION;
                break;
            case SXML_REGISTER_ATTRIBUTE_TALLY:
                reads = row | SXML_FACT_REDUCTION;
                branch = instruction.target;
                branch_facts = facts;
                has_branch = true;
                break;
            case SXML_REGISTER_TALLY_JOIN:
                if (plan->reduction != SXML_REGISTER_COUNT || instruction.operand >= SXML_REGISTER_MAX_TEXT) {
                    return false;
                }
                reads = SXML_FACT_HASH | SXML_FACT_REDUCTION | (1U << instruction.operand);
                target = instruction.target;
                break;
            case SXML_REGISTER_TALLY:
                reads = row | SXML_FACT_REDUCTION;
                target = instruction.target;
                break;
            case SXML_REGISTER_FINISH_REDUCTION:
                if ((facts & SXML_FACT_REDUCTION) == 0) {
                    return false;
                }
                has_finish = true;
                continue;
            case SXML_REGISTER_OPEN_HASH:
                if ((facts & SXML_FACT_HASH) != 0) {
                    return false;
                }
                facts |= SXML_FACT_HASH;
                break;
            case SXML_REGISTER_HASH_COUNT:
                if ((facts & SXML_FACT_SORTED) != 0) {
                    return false;
                }
                reads = SXML_FACT_HASH | row;
                break;
            case SXML_REGISTER_SORT_KEYS:
                if ((facts & SXML_FACT_SORTED) != 0) {
                    return false;
                }
                reads = SXML_FACT_HASH;
                facts |= SXML_FACT_SORTED;
                break;
            case SXML_REGISTER_NEXT_KEY:
                reads = SXML_FACT_SORTED;
                facts &= ~(unsigned)SXML_FACT_TEXT_MASK;
                branch = instruction.target;
                branch_facts = facts;
                has_branch = true;
                facts |= 3U;
                break;
            case SXML_REGISTER_LOOKUP_COUNT:
                if (instruction.operand >= SXML_REGISTER_MAX_TEXT || instruction.target >= SXML_REGISTER_MAX_TEXT) {
                    return false;
                }
                reads = SXML_FACT_HASH | (1U << instruction.operand);
                facts |= 1U << instruction.target;
                break;
            case SXML_REGISTER_READ_FIELD:
                if (instruction.operand >= plan->field_count || instruction.target >= SXML_REGISTER_MAX_TEXT) {
                    return false;
                }
                reads = row;
                facts |= 1U << instruction.target;
                break;
            case SXML_REGISTER_DECIMAL_GE:
            case SXML_REGISTER_TEXT_EQUALS:
                if (instruction.operand >= SXML_REGISTER_MAX_TEXT) {
                    return false;
                }
                reads = 1U << instruction.operand;
                facts |= SXML_FACT_PREDICATE;
                break;
            case SXML_REGISTER_JUMP_FALSE:
                reads = SXML_FACT_PREDICATE;
                branch = instruction.target;
                branch_facts = facts;
                has_branch = true;
                break;
            case SXML_REGISTER_APPEND_ROW:
                reads = output_reads;
                break;
            case SXML_REGISTER_JUMP:
                target = instruction.target;
                break;
            case SXML_REGISTER_FINISH_TEXT:
                if ((facts & SXML_FACT_BUFFER) == 0 || plan->continuation.value != 0) {
                    return false;
                }
                has_finish = true;
                continue;
            case SXML_REGISTER_APPEND_MAP_KEYS:
            case SXML_REGISTER_COUNT_COLLECTION:
            case SXML_REGISTER_READ_STRING_LENGTH:
            case SXML_REGISTER_TEST_STRING_CONTAINS:
            case SXML_REGISTER_SUM_POLYNOMIAL:
            case SXML_REGISTER_REPORT_CHILD_COUNTS:
            case SXML_REGISTER_CHILD_WITNESS_PREFIX:
            default:
                return false;
            }
            if ((incoming[program_counter].initialized & reads) != reads || target >= plan->instruction_count ||
                (has_branch && branch >= plan->instruction_count)) {
                return false;
            }
            changed |= include_edge(&incoming[target], facts);
            if (has_branch) {
                changed |= include_edge(&incoming[branch], branch_facts);
            }
        }
    } while (changed);
    return has_finish;
}
