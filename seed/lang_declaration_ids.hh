//===--- lang_declaration_ids.hh - Defining identities --------------===//
#pragma once

#include <compare>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace cod::language {

// CoD v0.7.0 Modules, Declaration identities. These values describe a
// resolved snapshot only. They do not identify a stored graph entry.
struct DeclarationUuid {
  std::uint64_t high = 0, low = 0;
  auto operator<=>(const DeclarationUuid &) const = default;
};

enum class DeclarationRole : unsigned char {
  nominal = 1, family, method, symbol, knowhow, cap, global, member, constructor, native
};

inline DeclarationUuid definition_uuid(std::uint64_t module, std::uint64_t occurrence, DeclarationRole role) {
  if (occurrence > (std::numeric_limits<std::uint64_t>::max() >> 8))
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
