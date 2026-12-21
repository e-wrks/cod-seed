//===--- lang_declaration_ids.hh - Defining identities --------------===//
#pragma once

#include "cod_sha256.h"

#include <compare>
#include <initializer_list>
#include <string>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace cod::language {

// v0.7.1 Modules, Stable UUID derivation. A zero parent means that
// resolution provided no package key. Loose handles stay graph-local.
struct DeclarationUuid {
  std::uint64_t high = 0, low = 0;
  // Local coordinates occupy the low 62 bits only.
  bool stable() const { return (low >> 62) == 2; }
  auto operator<=>(const DeclarationUuid &) const = default;
};

constexpr DeclarationUuid cod_namespace{0x2dc9d9826c874666, 0x9b48170605f0bf3f};

inline std::string canonical_octets(DeclarationUuid id) {
  std::string bytes;
  for (auto word : {id.high, id.low})
    for (unsigned i = 0; i < 8; ++i) bytes += static_cast<char>(word >> (56 - i * 8));
  return bytes;
}

inline void append_key_field(std::string &out, std::string_view value) {
  if (value.size() > UINT32_MAX) throw std::length_error("definition key field exceeds UInt32");
  for (unsigned i = 0; i < 4; ++i) out += static_cast<char>(value.size() >> (24 - i * 8));
  out.append(value);
}

inline std::string definition_fields(std::initializer_list<std::string_view> fields) {
  std::string out;
  for (auto field : fields) append_key_field(out, field);
  return out;
}

inline DeclarationUuid derive_uuid(DeclarationUuid parent, std::initializer_list<std::string_view> fields) {
  auto key = canonical_octets(parent);
  for (auto field : fields) append_key_field(key, field);
  std::uint8_t digest[32];
  cod_sha256(key.data(), key.size(), digest);
  digest[6] = (digest[6] & 15) | 128;
  digest[8] = (digest[8] & 63) | 128;
  DeclarationUuid result;
  for (unsigned i = 0; i < 8; ++i) {
    result.high = (result.high << 8) | digest[i];
    result.low = (result.low << 8) | digest[8 + i];
  }
  return result;
}

inline DeclarationUuid catalog_uuid(std::string_view catalog) {
  return derive_uuid(cod_namespace, {"catalog", catalog});
}

inline DeclarationUuid builtin_uuid(std::string_view module, std::string_view kind, std::string_view name) {
  static const auto builtin = catalog_uuid("builtin");
  return derive_uuid(derive_uuid(builtin, {"module", module}), {kind, name});
}

enum class DeclarationRole : unsigned char {
  nominal = 1, family, method, symbol, knowhow, cap, global, member, constructor, native
};

inline DeclarationUuid definition_uuid(std::uint64_t module, std::uint64_t occurrence, DeclarationRole role) {
  if (occurrence > (std::numeric_limits<std::uint64_t>::max() >> 10))
    throw std::length_error("declaration coordinate exceeds the source profile");
  return {module, occurrence * 256 + static_cast<unsigned>(role)};
}

// Origin is a resolved module path relative to the loader's root. No
// public, imported or declared identifier participates. Reserve zero
// for builtin definitions and check collisions in the loaded graph.
inline std::uint64_t module_namespace(unsigned domain, std::string_view origin) {
  std::uint64_t key = 0;
  for (unsigned char byte : origin) key = (key * 131 + byte) % (std::uint64_t{1} << 56);
  return key + (std::uint64_t{domain} << 56);
}

} // namespace cod::language
