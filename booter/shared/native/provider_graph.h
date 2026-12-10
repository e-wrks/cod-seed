#ifndef COD_NATIVE_PROVIDER_GRAPH_H
#define COD_NATIVE_PROVIDER_GRAPH_H

#include "provider_here.h"

static inline void cod_provider_graph_preamble(cod_provider_text *header, cod_provider_text *stubs) {
    cod_provider_print(header, "enum { COD_NATIVE_REGION_UNKNOWN = 0, COD_NATIVE_REGION_RAM = 1, "
        "COD_NATIVE_REGION_DBMR_BUILDER = 2, COD_NATIVE_REGION_DBMR_READER = 3 };\n\n");
    cod_provider_print(stubs, "#include <string.h>\n\n"
        "extern uint64_t cod_lang_graph_region_kind(const void *owner);\n\n");
}

static inline void cod_provider_graph_carrier(cod_provider_text *header, const char *view) {
    cod_provider_print(header, "typedef struct %s {\n"
        "    const void *native_base;\n    uint64_t count;\n    void *owner;\n    uint64_t offset;\n    uint64_t storage;\n"
        "} %s;\n", view, view);
}

static inline void cod_provider_graph_narrow(cod_provider_text *header, cod_provider_text *stubs,
                                             const char *readable, const char *writable) {
    cod_provider_print(header, "%s %s_as_const(%s loan);\n", readable, writable, writable);
    cod_provider_print(stubs, "%s %s_as_const(%s loan) {\n"
        "    return (%s){loan.native_base, loan.count, loan.owner, loan.offset, loan.storage};\n}\n",
        readable, writable, writable, readable);
}

static inline void cod_provider_graph_view(cod_provider_text *header, cod_provider_text *stubs,
                                           const char *view, const char *carrier,
                                           uint64_t size32, uint64_t size64, uint64_t align32, uint64_t align64) {
    if (carrier) cod_provider_print(header, "typedef %s %s;\n", carrier, view);
    else cod_provider_graph_carrier(header, view);
    cod_provider_print(header, "uint64_t %s_ptr_bits(%s loan);\nuint64_t %s_region_kind(%s loan);\nint %s_valid(%s loan);\n",
        view, view, view, view, view, view);
    cod_provider_print(stubs, "_Static_assert(sizeof(%s) == 5 * sizeof(uint64_t) && offsetof(%s, owner) == 2 * sizeof(uint64_t)"
        " && offsetof(%s, offset) == 3 * sizeof(uint64_t) && offsetof(%s, storage) == 4 * sizeof(uint64_t),"
        " \"unexpected graph record loan layout\");\n"
        "extern uint64_t cod_lang_graph_region_ptr_bits(const void *owner);\n"
        "uint64_t %s_ptr_bits(%s loan) {\n"
        "    return loan.owner && (loan.storage == COD_NATIVE_STORAGE_REGION || loan.storage == COD_NATIVE_STORAGE_LEXICAL)\n"
        "        ? cod_lang_graph_region_ptr_bits(loan.owner) : 0;\n"
        "}\n",
        view, view, view, view, view, view);
    cod_provider_print(stubs, "uint64_t %s_region_kind(%s loan) {\n"
        "    return loan.storage == COD_NATIVE_STORAGE_REGION ? cod_lang_graph_region_kind(loan.owner) : COD_NATIVE_REGION_UNKNOWN;\n"
        "}\n",
        view, view);
    cod_provider_print(stubs, "static const uint8_t *%s_payload(%s loan, uint64_t width) {\n"
        "    if (loan.count != 1 || (width != 32 && width != 64)) return NULL;\n"
        "    return cod_array_data(NULL, 1, loan.owner, loan.offset, loan.storage,\n"
        "                          width == 32 ? %" PRIu64 " : %" PRIu64 ", width == 32 ? %" PRIu64 " : %" PRIu64 ");\n"
        "}\n"
        "int %s_valid(%s loan) { return %s_payload(loan, %s_ptr_bits(loan)) != NULL; }\n",
        view, view, size32, size64, align32, align64, view, view, view, view);
}

static inline void cod_provider_graph_word(cod_provider_text *header, cod_provider_text *stubs, const char *view,
                                           const char *field, uint64_t offset32, uint64_t offset64, bool writable) {
    cod_provider_print(header, "int %s_read_%s(%s loan, uint64_t *value);\n", view, field, view);
    cod_provider_print(stubs, "int %s_read_%s(%s loan, uint64_t *value) {\n"
        "    const uint64_t width = %s_ptr_bits(loan);\n"
        "    const uint8_t *payload = %s_payload(loan, width);\n"
        "    if (!payload) return 0;\n"
        "    memcpy(value, payload + (width == 32 ? %" PRIu64 " : %" PRIu64 "), sizeof(*value));\n"
        "    return 1;\n}\n",
        view, field, view, view, view, offset32, offset64);
    if (!writable) return;
    cod_provider_print(header, "int %s_write_%s(%s loan, uint64_t value);\n", view, field, view);
    cod_provider_print(stubs, "int %s_write_%s(%s loan, uint64_t value) {\n"
        "    const uint64_t width = %s_ptr_bits(loan);\n"
        "    uint8_t *payload = (uint8_t *)%s_payload(loan, width);\n"
        "    if (!payload) return 0;\n"
        "    memcpy(payload + (width == 32 ? %" PRIu64 " : %" PRIu64 "), &value, sizeof(value));\n"
        "    return 1;\n}\n",
        view, field, view, view, view, offset32, offset64);
}

static inline void cod_provider_graph_select(cod_provider_text *header, cod_provider_text *stubs, const char *view,
                                           const char *field, const char *child, uint64_t offset32, uint64_t offset64) {
    cod_provider_print(header, "%s %s_select_%s(%s loan);\n", child, view, field, view);
    cod_provider_print(stubs, "%s %s_select_%s(%s loan) {\n"
        "    const uint64_t width = %s_ptr_bits(loan);\n"
        "    const uint8_t *payload = %s_payload(loan, width);\n"
        "    uint64_t offset = 0;\n"
        "    if (!payload) return (%s){0};\n"
        "    if (width == 32) {\n"
        "        uint32_t narrow;\n"
        "        memcpy(&narrow, payload + %" PRIu64 ", sizeof(narrow));\n"
        "        offset = narrow;\n"
        "    } else {\n"
        "        memcpy(&offset, payload + %" PRIu64 ", sizeof(offset));\n"
        "    }\n",
        child, view, field, view, view, view, child, offset32, offset64);
}

static inline void cod_provider_graph_edge(cod_provider_text *header, cod_provider_text *stubs, const char *view,
                                           const char *field, const char *child, uint64_t offset32, uint64_t offset64,
                                           bool nullable) {
    cod_provider_graph_select(header, stubs, view, field, child, offset32, offset64);
    cod_provider_print(stubs, "    return (%s){NULL, %s, loan.owner, offset, loan.storage};\n}\n",
        child, nullable ? "offset != 0" : "1");
}

static inline void cod_provider_graph_array_edge(cod_provider_text *header, cod_provider_text *stubs, const char *view,
                                                 const char *field, const char *child,
                                                 uint64_t offset32, uint64_t offset64) {
    cod_provider_graph_select(header, stubs, view, field, child, offset32, offset64);
    cod_provider_print(stubs, "    uint64_t words[2];\n"
        "    if (!offset) return (%s){0};\n"
        "    const void *array = cod_array_data(NULL, 1, loan.owner, offset, loan.storage, sizeof(words), _Alignof(uint64_t));\n"
        "    if (!array) return (%s){0};\n"
        "    memcpy(words, array, sizeof(words));\n"
        "    if (words[1] != sizeof(words) || offset > UINT64_MAX - words[1]) return (%s){0};\n"
        "    const %s result = {NULL, words[0], loan.owner, offset + words[1], loan.storage};\n"
        "    return %s_data(result) ? result : (%s){0};\n}\n",
        child, child, child, child, child, child);
}

static inline void cod_provider_graph_set_edge(cod_provider_text *header, cod_provider_text *stubs,
                                               const char *view, const char *field, const char *child,
                                               uint64_t offset32, uint64_t offset64, bool nullable) {
    cod_provider_print(header, "int %s_set_%s(%s loan, %s target);\n", view, field, view, child);
    cod_provider_print(stubs, "int %s_set_%s(%s loan, %s target) {\n"
        "    const uint64_t width = %s_ptr_bits(loan);\n"
        "    uint8_t *payload = (uint8_t *)%s_payload(loan, width);\n"
        "    if (!payload || target.storage != loan.storage || target.owner != loan.owner) return 0;\n",
        view, field, view, child, view, view);
    if (nullable) {
        cod_provider_print(stubs, "    if (!target.count) {\n"
            "        if (target.offset) return 0;\n"
            "    } else if (!target.offset || !%s_valid(target)) return 0;\n", child);
    } else {
        cod_provider_print(stubs, "    if (!target.offset || !%s_valid(target)) return 0;\n", child);
    }
    cod_provider_print(stubs, "    if (width == 32) {\n"
        "        uint32_t narrow = (uint32_t)target.offset;\n"
        "        memcpy(payload + %" PRIu64 ", &narrow, sizeof(narrow));\n"
        "    } else {\n"
        "        memcpy(payload + %" PRIu64 ", &target.offset, sizeof(target.offset));\n"
        "    }\n    return 1;\n}\n", offset32, offset64);
}

#endif
