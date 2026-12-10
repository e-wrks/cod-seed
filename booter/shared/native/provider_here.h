#ifndef COD_NATIVE_PROVIDER_HERE_H
#define COD_NATIVE_PROVIDER_HERE_H

#include "provider_text.h"
#include <inttypes.h>

enum { cod_provider_here_value, cod_provider_here_protected, cod_provider_here_invalid };

typedef struct {
    const char *scalar;
    bool read_only;
    bool single_element;
    bool graph_record;
} cod_provider_view;

typedef struct {
    const cod_provider_field *fields;
    const uint64_t *offsets;
    size_t count;
    uint64_t size;
    uint64_t alignment;
    const char *spelling;
} cod_provider_row;

static inline void cod_provider_here_preamble(cod_provider_text *header) {
    cod_provider_print(header, "typedef uint32_t cod_native_here_step;\nenum {\n"
        "    COD_NATIVE_HERE_VALUE = %d,\n    COD_NATIVE_HERE_PROTECTED = %d,\n"
        "    COD_NATIVE_HERE_INVALID = %d\n};\n\n",
        cod_provider_here_value, cod_provider_here_protected, cod_provider_here_invalid);
}

static inline void cod_provider_element(cod_provider_text *output, const char *name, size_t index, cod_provider_view view) {
    if (view.scalar) cod_provider_print(output, "%s", view.scalar);
    else cod_provider_print(output, "cod_native_%s_row%zu", name, index);
}

static inline void cod_provider_invalid_view(cod_provider_text *output, const char *site, const char *access,
                                             const char *name, size_t index, cod_provider_view view) {
    cod_provider_print(output, "%s%scount > (uint64_t)PTRDIFF_MAX / sizeof(*%s%sbase)"
        " || (%s%scount && (!%s%sbase || (uintptr_t)%s%sbase %% _Alignof(",
        site, access, site, access, site, access, site, access, site, access);
    cod_provider_element(output, name, index, view);
    cod_provider_print(output, ")))");
}

static inline void cod_provider_array_preamble(cod_provider_text *header, cod_provider_text *stubs) {
    cod_provider_print(header, "enum { COD_NATIVE_STORAGE_DIRECT = 0, COD_NATIVE_STORAGE_REGION = 1, "
        "COD_NATIVE_STORAGE_LEXICAL = 2 };\n\n");
    cod_provider_print(stubs,
        "extern void *cod_lang_region_address(void *owner, uint64_t offset, uint64_t bytes);\n"
        "struct cod_lang_lexical_span;\n"
        "extern void *cod_lang_lexical_span_address(const struct cod_lang_lexical_span *span, uint64_t offset, uint64_t bytes);\n\n"
        "static const void *cod_array_data(const void *base, uint64_t count, void *owner, uint64_t offset,\n"
        "                                  uint64_t storage, uint64_t stride, uint64_t alignment) {\n"
        "    if (count > (uint64_t)PTRDIFF_MAX / stride) return NULL;\n"
        "    if (storage == COD_NATIVE_STORAGE_REGION)\n"
        "        base = cod_lang_region_address(owner, offset, count * stride);\n"
        "    else if (storage == COD_NATIVE_STORAGE_LEXICAL)\n"
        "        base = cod_lang_lexical_span_address(owner, offset, count * stride);\n"
        "    else if (storage != COD_NATIVE_STORAGE_DIRECT) return NULL;\n"
        "    return base && (uintptr_t)base %% alignment == 0 ? base : NULL;\n"
        "}\n\n");
}

static inline void cod_provider_outbound_view(cod_provider_text *header, cod_provider_text *stubs,
                                              const char *view, const char *element, bool read_only) {
    const char *access = read_only ? "const " : "";
    cod_provider_print(header, "typedef struct %s {\n    %s%s *native_base;\n"
        "    uint64_t count;\n    void *owner;\n    uint64_t offset;\n    uint64_t storage;\n} %s;\n",
        view, access, element, view);
    cod_provider_print(header, "%s%s *%s_data(%s loan);\n", access, element, view, view);
    cod_provider_print(stubs, "_Static_assert(sizeof(%s) == 5 * sizeof(uint64_t)"
        " && offsetof(%s, count) == sizeof(uint64_t)"
        " && offsetof(%s, owner) == 2 * sizeof(uint64_t)"
        " && offsetof(%s, offset) == 3 * sizeof(uint64_t)"
        " && offsetof(%s, storage) == 4 * sizeof(uint64_t), \"unexpected native loan layout\");\n"
        "%s%s *%s_data(%s loan) {\n    return ",
        view, view, view, view, view, access, element, view, view);
    if (!read_only) cod_provider_print(stubs, "(%s *)", element);
    cod_provider_print(stubs, "cod_array_data(loan.native_base, loan.count, loan.owner, loan.offset, loan.storage,\n"
        "                          sizeof(*loan.native_base), _Alignof(%s));\n}\n", element);
}

static inline void cod_provider_write_view(cod_provider_text *header, cod_provider_text *stubs, const char *name,
                                           size_t index, cod_provider_view view, const cod_provider_row *row,
                                           const char *outbound) {
    if (!view.scalar) {
        cod_provider_print(header, "typedef struct cod_native_%s_row%zu {\n", name, index);
        for (size_t i = 0; i < row->count; ++i)
            cod_provider_print(header, "    %s %s;\n", row->fields[i].type, row->fields[i].name);
        cod_provider_print(header, "} cod_native_%s_row%zu;\n", name, index);
        cod_provider_print(stubs, "_Static_assert(sizeof(cod_native_%s_row%zu) == %" PRIu64
            " && _Alignof(cod_native_%s_row%zu) == %" PRIu64 ", \"unexpected native row layout\");\n",
            name, index, row->size, name, index, row->alignment);
        for (size_t i = 0; i < row->count; ++i)
            cod_provider_print(stubs, "_Static_assert(offsetof(cod_native_%s_row%zu, %s) == %" PRIu64
                ", \"unexpected native row offset\");\n", name, index, row->fields[i].name, row->offsets[i]);
    }
    if (outbound) {
        cod_provider_outbound_view(header, stubs, outbound, view.scalar ? view.scalar : row->spelling,
                                   view.read_only);
        return;
    }
    cod_provider_print(header, "typedef struct cod_native_%s_view%zu {\n    %s",
                       name, index, view.read_only ? "const " : "");
    cod_provider_element(header, name, index, view);
    cod_provider_print(header, " *base;\n    uint64_t count;\n} cod_native_%s_view%zu;\n", name, index);
    cod_provider_print(stubs, "_Static_assert(sizeof(cod_native_%s_view%zu) == 2 * sizeof(uint64_t)"
        " && offsetof(cod_native_%s_view%zu, count) == sizeof(uint64_t), \"unexpected native view layout\");\n",
        name, index, name, index);
}

static inline void cod_provider_check_outbound_view(cod_provider_text *stubs, const char *name,
                                                    size_t view, size_t argument) {
    cod_provider_print(stubs, "    if (!arg%zu || ((arg%zu->count || arg%zu->storage != COD_NATIVE_STORAGE_DIRECT)"
        " && !cod_native_%s_view%zu_data(*arg%zu))) return COD_NATIVE_BOUNDARY_ERROR;\n",
        argument, argument, argument, name, view, argument);
}

static inline void cod_provider_check_single_view(cod_provider_text *stubs, const char *name,
                                                  size_t view, size_t argument) {
    cod_provider_print(stubs, "    if (!arg%zu || arg%zu->count != 1 || !cod_native_%s_view%zu_data(*arg%zu))"
        " return COD_NATIVE_BOUNDARY_ERROR;\n", argument, argument, name, view, argument);
}

static inline void cod_provider_here_outbound_parameters(cod_provider_text *output, const char *name,
                                                         size_t first, size_t count, bool indirect) {
    for (size_t i = 0; i < count; ++i)
        cod_provider_print(output, ", %scod_native_%s_view%zu %sarg%zu", indirect ? "const " : "",
                           name, first + i, indirect ? "*" : "", i);
}

static inline void cod_provider_here_signature(cod_provider_text *output, const char *name, const char *handle,
                                               const char *type, size_t first, size_t count) {
    cod_provider_print(output, "cod_native_status cod_native_%s_call(const cod_native_%s_borrow *handle", name, handle);
    cod_provider_here_outbound_parameters(output, name, first, count, true);
    cod_provider_print(output, ", cod_native_%s_callback body, void *context, cod_native_here_step *completion, %s *value)",
                       name, type);
}

static inline void cod_provider_write_here(cod_provider_text *header, cod_provider_text *stubs, const char *name,
                                           const char *handle, const cod_provider_view *views, size_t count,
                                           const cod_provider_view *outbound, size_t outbound_count,
                                           bool managed, const char *enum_type) {
    const char *type = enum_type ? enum_type : "uint8_t";
    if (managed)
        cod_provider_print(header, "typedef cod_native_%s_view1 cod_native_%s_view0;\n"
            "#define cod_native_%s_view0_data cod_native_%s_view1_data\n", name, name, name, name);
    cod_provider_print(header, "typedef struct cod_native_%s_arrays {\n", name);
    for (size_t i = 0; i < count; ++i)
        cod_provider_print(header, "    cod_native_%s_view%zu array%zu;\n", name, i, i);
    cod_provider_print(header, "} cod_native_%s_arrays;\n"
        "typedef cod_native_here_step (*cod_native_%s_callback)(void *context, const cod_native_%s_arrays *views, %s *feedback);\n",
        name, name, name, type);
    if (!managed)
        for (size_t i = 0; i < count; ++i)
            cod_provider_print(stubs, "_Static_assert(offsetof(cod_native_%s_arrays, array%zu) == "
                "%zu * 2 * sizeof(uint64_t), \"unexpected native array offset\");\n", name, i, i);

    cod_provider_here_signature(header, name, handle, type, count, outbound_count);
    cod_provider_print(header, ";\ncod_native_status cod_native_%s_impl(cod_native_%s_borrow handle", name, handle);
    cod_provider_here_outbound_parameters(header, name, count, outbound_count, false);
    cod_provider_print(header, ", cod_native_%s_callback run, void *loan, %s *value);\n"
        "int cod_native_%s_validate_impl(cod_native_%s_borrow handle, const cod_native_%s_arrays *views);\n\n",
        name, type, name, handle, name);

    cod_provider_print(stubs, "typedef struct cod_native_%s_state {\n    cod_native_%s_borrow handle;\n"
        "    cod_native_%s_callback body;\n    void *context;\n    cod_native_here_step completion;\n",
        name, handle, name);
    if (managed) cod_provider_print(stubs, "    const cod_native_%s_view0 *original;\n", name);
    cod_provider_print(stubs, "} cod_native_%s_state;\n\n"
        "static cod_native_here_step cod_native_%s_run(void *context, const cod_native_%s_arrays *views, %s *feedback) {\n"
        "    cod_native_%s_state *state = context;\n"
        "    if (state->completion != COD_NATIVE_HERE_VALUE) return state->completion;\n"
        "    if (!views || !feedback) return state->completion = COD_NATIVE_HERE_INVALID;\n",
        name, name, name, type, name);
    if (managed) {
        cod_provider_print(stubs, "    const cod_native_%s_view0 *original = state->original;\n"
            "    if (views->array0.storage != original->storage || views->array0.owner != original->owner ||\n"
            "        views->array0.offset != original->offset || views->array0.count != original->count ||\n"
            "        views->array0.native_base != original->native_base)\n"
            "        return state->completion = COD_NATIVE_HERE_INVALID;\n", name);
    } else for (size_t i = 0; i < count; ++i) {
        char site[sizeof("views->array") + 3 * sizeof(size_t)];
        snprintf(site, sizeof(site), "views->array%zu", i);
        cod_provider_print(stubs, "    if (");
        cod_provider_invalid_view(stubs, site, ".", name, i, views[i]);
        cod_provider_print(stubs, ") return state->completion = COD_NATIVE_HERE_INVALID;\n");
    }
    cod_provider_print(stubs, "    if (!cod_native_%s_validate_impl(state->handle, views)) "
        "return state->completion = COD_NATIVE_HERE_INVALID;\n", name);
    if (enum_type) {
        cod_provider_print(stubs, "    %s normal = 0;\n"
            "    state->completion = state->body(state->context, views, &normal);\n"
            "    if (state->completion != COD_NATIVE_HERE_VALUE) return state->completion;\n"
            "    if (!%s_valid(normal)) return state->completion = COD_NATIVE_HERE_INVALID;\n"
            "    *feedback = normal;\n    return COD_NATIVE_HERE_VALUE;\n}\n\n", type, type);
    } else {
        cod_provider_print(stubs, "    return state->completion = state->body(state->context, views, feedback);\n}\n\n");
    }
    cod_provider_here_signature(stubs, name, handle, type, count, outbound_count);
    cod_provider_print(stubs, " {\n"
        "    if (!handle || !body || !context || !completion || !value)\n"
        "        return COD_NATIVE_BOUNDARY_ERROR;\n");
    for (size_t i = 0; i < outbound_count; ++i) {
        if (outbound[i].graph_record)
            cod_provider_print(stubs, "    if (!arg%zu || !cod_native_%s_view%zu_valid(*arg%zu))"
                " return COD_NATIVE_BOUNDARY_ERROR;\n", i, name, count + i, i);
        else if (outbound[i].single_element) cod_provider_check_single_view(stubs, name, count + i, i);
        else cod_provider_check_outbound_view(stubs, name, count + i, i);
    }
    if (managed)
        cod_provider_print(stubs, "    if (arg0->storage != COD_NATIVE_STORAGE_REGION && arg0->storage != COD_NATIVE_STORAGE_LEXICAL)"
            " return COD_NATIVE_BOUNDARY_ERROR;\n");
    cod_provider_print(stubs,
        "    cod_native_%s_state state = {*handle, body, context, COD_NATIVE_HERE_VALUE%s};\n"
        "    %s result = 0;\n"
        "    const cod_native_status status = cod_native_%s_impl(*handle", name, managed ? ", arg0" : "", type, name);
    for (size_t i = 0; i < outbound_count; ++i) cod_provider_print(stubs, ", *arg%zu", i);
    cod_provider_print(stubs, ", cod_native_%s_run, &state, &result);\n", name);
    if (enum_type)
        cod_provider_print(stubs, "    if (state.completion == COD_NATIVE_HERE_VALUE && status == COD_NATIVE_OK && !%s_valid(result))\n"
            "        state.completion = COD_NATIVE_HERE_INVALID;\n", type);
    cod_provider_print(stubs,
        "    *completion = state.completion;\n"
        "    if (state.completion == COD_NATIVE_HERE_VALUE && status == COD_NATIVE_OK) *value = result;\n"
        "    return state.completion == COD_NATIVE_HERE_INVALID ? COD_NATIVE_BOUNDARY_ERROR : status;\n}\n\n");
}

#endif
