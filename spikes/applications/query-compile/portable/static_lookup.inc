/* Resolve closed lookup operands in the checked unit. The original expressions
   still execute, preserving casts, name validation and their dynamic errors. */
typedef struct lookup_binding {
    uint32_t slot;
    const sxml_ir_expression *value;
    const struct lookup_binding *outer;
} lookup_binding;

static const lookup_binding *lookup_scope;
static unsigned lookup_module;

static unsigned lookup_package(unsigned module) {
    const sxml_ir_static_context *context = &unit->static_context;
    if (module && unit->modules[module].has_static_context) context=&unit->modules[module].static_context;
    return context->package_number ? context->package_number : 1;
}

static const sxml_ir_expression *lookup_origin(sxml_ir_atom *atom) {
    for (const lookup_binding *row = lookup_scope; row; row = row->outer) {
        if (atom->atom_kind != SXML_IR_ATOM_KIND_SLOT) break;
        if (row->slot != atom->slot.value) continue;
        const sxml_ir_expression *e = row->value;
        if (e->expression_kind == SXML_IR_EXPRESSION_KIND_COERCE) *atom = e->coercion.value;
        else if (e->expression_kind == SXML_IR_EXPRESSION_KIND_ATOM) *atom = e->atom;
        else return e;
    }
    return NULL;
}

static bool lookup_constant(sxml_ir_atom a, sxml_atomic_datum *d) {
    if (lookup_origin(&a) || a.atom_kind != SXML_IR_ATOM_KIND_CONSTANT) return false;
    sxml_sequence value = sxml_ir_unit_get_constant(unit, a.constant);
    uint64_t n = 0;
    check(sxml_sequence_count(value, &error, &n));
    return n == 1 && sxml_atomic_item_get_datum(value.content, d) == SXML_STATUS_OK;
}

static bool is_fn(sxml_ir_function_target t, const char *local) {
    return t.target_kind == SXML_IR_FUNCTION_TARGET_KIND_NATIVE &&
           t.native_function->function_namespace == SXML_NAMESPACE_FUNCTIONS &&
           equals(t.native_function->local_name, local);
}

static bool lookup_name(sxml_ir_atom a, sxml_name_identifier *name) {
    const sxml_ir_expression *e = lookup_origin(&a);
    sxml_atomic_datum d;
    if (!e) {
        if (!lookup_constant(a, &d) || d.datum_kind != SXML_DATUM_KIND_QNAME) return false;
        *name = d.datum_details.qname.expanded_name;
        return true;
    }
    if (e->expression_kind == SXML_IR_EXPRESSION_KIND_CAST &&
        e->cast.target_type.index == SXML_TYPE_XS_QNAME &&
        e->cast.value.atom_kind == SXML_IR_ATOM_KIND_CONSTANT) {
        sxml_sequence folded = sxml_sequence_empty();
        sxml_cast_request request = {
            .value = sxml_ir_unit_get_constant(unit,e->cast.value.constant),
            .target_type = e->cast.target_type, .allows_empty = e->cast.allows_empty,
            .namespace_bindings = e->cast.namespace_bindings.namespace_binding_count
                ? sxml_ir_unit_get_namespace_bindings(unit,e->cast.namespace_bindings) : sem_namespaces};
        if (sxml_cast_make_value(sxml_processor_get_item_heap(processor), &request, &folded) != SXML_STATUS_OK)
            return false;
        bool known = sxml_atomic_item_get_datum(folded.content, &d) == SXML_STATUS_OK && d.datum_kind == SXML_DATUM_KIND_QNAME;
        if (known) *name = d.datum_details.qname.expanded_name;
        sxml_sequence_release(folded);
        return known;
    }
    if (e->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL || !is_fn(e->static_call.target, "QName")) return false;
    sxml_ir_atom_view args = sxml_ir_unit_get_atoms(unit, e->static_call.arguments);
    sxml_atomic_datum u, s;
    if (args.atom_count != 2 || !lookup_constant(args.atoms[0], &u) || u.datum_kind != SXML_DATUM_KIND_STRING ||
        !lookup_constant(args.atoms[1], &s) || s.datum_kind != SXML_DATUM_KIND_STRING) return false;
    sxml_byte_view local = s.datum_details.string.utf8;
    const uint8_t *colon = memchr(local.bytes, ':', local.byte_count);
    if (colon) {
        size_t offset = (size_t)(colon - local.bytes) + 1;
        local.bytes += offset;
        local.byte_count -= offset;
    }
    sxml_name_pool *pool=sxml_processor_get_name_pool(processor);
    sxml_namespace_uri_identifier uri;
    check(sxml_name_pool_intern_namespace_uri(pool,u.datum_details.string.utf8,&uri));
    return local.byte_count && sxml_name_pool_intern_name(pool,
        &(sxml_name_request){.namespace_uri=uri, .local_name=local}, name) == SXML_STATUS_OK;
}

static void sem_lookup(const sxml_ir_expression *e) {
    if (!is_fn(e->static_call.target, "function-lookup")) return;
    sxml_ir_atom_view args = sxml_ir_unit_get_atoms(unit, e->static_call.arguments);
    sxml_name_identifier name;
    sxml_atomic_datum arity;
    if (args.atom_count < 2 || !lookup_name(args.atoms[0], &name) ||
        !lookup_constant(args.atoms[1], &arity) || arity.datum_kind != SXML_DATUM_KIND_INTEGER) return;
    int64_t count = arity.datum_details.integer;
    if (count < 0) { fputs("<lookup missing=\"1\"/>", stdout); return; }
    unsigned caller=lookup_package(e->static_call.module_number ? e->static_call.module_number : lookup_module);
    const sxml_ir_function *visible=NULL;
    unsigned target=0;
    for (unsigned i=1; i<unit->function_count; ++i) {
        const sxml_ir_function *f=&unit->functions[i];
        if (f->function_name.index!=name.index || (int64_t)f->parameter_count!=count ||
            f->defining_function.value || f->captured_variables.atom_count) continue;
        if (lookup_package(f->module_number)==caller) { visible=f;target=i;break; }
        if (!visible && !f->is_private) { visible=f;target=i; }
    }
    if (visible) {
        printf("<lookup function=\"%u\"",target);sem_type(visible->signature);fputs("/>",stdout);
        return;
    }
    sxml_function_entry entry = {0};
    check(sxml_function_table_find(sxml_processor_get_function_table(processor),
            &(sxml_function_query){.function_name=name, .arity=(size_t)count}, &entry));
    if (entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NATIVE) {
        const sxml_native_function *row = entry.native_function;
        if (row->properties & (SXML_NATIVE_FUNCTION_READS_CONTEXT_POSITION | SXML_NATIVE_FUNCTION_READS_CONTEXT_SIZE)) return;
        for (size_t j=(size_t)count; j<row->parameters.function_parameter_count; ++j)
            if (row->parameters.function_parameters[j].parameter_default == SXML_PARAMETER_DEFAULT_CONTEXT_VALUE) return;
        fputs("<lookup", stdout);
        sem_target((sxml_ir_function_target){.target_kind=SXML_IR_FUNCTION_TARGET_KIND_NATIVE,.native_function=row});
    } else if (entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_CONSTRUCTOR) {
        fputs("<lookup namespace=\"xs\"", stdout); qname(name);
    } else {
        /* Unregistered schema constructors and context-bound zero-argument
           constructors need the module's schema context. */
        sxml_name_pool *pool=sxml_processor_get_name_pool(processor);
        sxml_name_parts parts; sxml_byte_view uri;
        check(sxml_name_pool_get_name_parts(pool,name,&parts));
        check(sxml_name_pool_get_namespace_uri(pool,parts.namespace_uri,&uri));
        if (equals(uri,"http://www.w3.org/2005/xpath-functions") ||
            equals(uri,"http://www.w3.org/2005/xpath-functions/math") ||
            equals(uri,"http://www.w3.org/2005/xpath-functions/array") ||
            equals(uri,"http://www.w3.org/2005/xpath-functions/map"))
            fputs("<lookup missing=\"1\"/>", stdout);
        return;
    }
    printf(" arity=\"%" PRId64 "\"",count); sem_type(entry.signature); fputs("/>",stdout);
}
