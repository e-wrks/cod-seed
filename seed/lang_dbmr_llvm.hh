//===--- lang_dbmr_llvm.hh - Seed facts for DBMR schema emission --------===//
#pragma once

#include "lang_checked_program.hh"
#include "lang_dbmr_llvm_c.h"

#include <llvm/IR/Module.h>

#include <tuple>

namespace cod::language {

class DbmrSchemaEmission {
  struct Shape {
    Type type;
    bool backed;
    llvm::Type *layout = nullptr;
    std::vector<cod_llvm_dbmr_field> fields = {};
    std::vector<cod_llvm_dbmr_member> members = {};
    std::string scalar_name = {}, defining_key = {};
    size_t axis = 0, element = 0;
  };
  const CheckedProgram &program_;
  llvm::Module &module_;
  const bool narrow_;
  const Location &at_;
  std::deque<Shape> shapes_;
  std::map<std::tuple<Type::Kind, size_t, bool>, size_t> indices_;

  static bool record(const Type &type) { return type.kind == Type::region_schema || type.kind == Type::product; }
  static bool scalar(const Type &type) {
    switch (type.kind) {
    case Type::integer: case Type::int32: case Type::uint8: case Type::uint32: case Type::uint64:
    case Type::boolean: case Type::float32: case Type::float64: case Type::enumeration: return true;
    default: return false;
    }
  }
  size_t add(const Type &type, bool backed) {
    if (!record(type) && !scalar(type) && !branded(type) && !(type.kind == Type::array && backed))
      implementation_gap(at_, "DBMR validation for " + type_name(type));
    backed = backed && (record(type) || type.kind == Type::array);
    auto [position, inserted] = indices_.try_emplace({type.kind, type.identity, backed}, shapes_.size());
    if (inserted) shapes_.push_back({type, backed});
    return position->second;
  }
  static cod_llvm_dbmr_text text(std::string_view value) { return {value.data(), value.size()}; }

  void describe_record(Shape &shape) {
    const auto &fields = program_.schemas.at(shape.type.identity).fields;
    const auto *physical = module_.getDataLayout().getStructLayout(llvm::cast<llvm::StructType>(shape.layout));
    for (size_t i = 0; i < fields.size(); ++i) {
      const auto &field = fields[i];
      const auto storage = field.storage == PlaceKind::value ? 'V'
                         : field.storage == PlaceKind::reference ? 'R' : 'P';
      shape.fields.push_back({text(field.source->name), physical->getElementOffset(i),
          add(field.type, field.stores_target()), storage, field.readonly_target() ? 'C' : 'M',
          field.source->fixed_binding ? 'F' : 'V'});
    }
  }

  cod_llvm_dbmr_shape describe(Shape &shape) const {
    const auto &dl = module_.getDataLayout();
    cod_llvm_dbmr_shape completed{};
    completed.bytes = dl.getTypeAllocSize(shape.layout).getFixedValue();
    completed.alignment = dl.getABITypeAlign(shape.layout).value();
    completed.backed = shape.backed;
    const auto &type = shape.type;
    if (record(type)) {
      const auto &definition = *program_.schemas.at(type.identity).source;
      completed.kind = type.kind == Type::region_schema ? 'R' : 'P';
      completed.module = text(definition.at.filename());
      completed.name = text(definition.name);
      completed.fields = shape.fields.data();
      completed.count = shape.fields.size();
    } else if (type.kind == Type::array) {
      const auto &definition = *program_.arrays.at(type.identity).source;
      completed.kind = 'A';
      completed.module = text(definition.at.filename());
      completed.name = text(definition.name);
      completed.axis = shape.axis;
      completed.element = shape.element;
    } else if (type.kind == Type::enumeration) {
      const auto &enumeration = program_.enums.at(type.identity);
      completed.kind = 'E';
      completed.module = text(enumeration.source->at.filename());
      completed.name = text(enumeration.source->name);
      shape.scalar_name = type_name(enumeration.backing);
      completed.backing = text(shape.scalar_name);
      std::vector<std::string_view> names(enumeration.members.size());
      for (const auto &[name, ordinal] : enumeration.spellings)
        if (names.at(ordinal).empty()) names[ordinal] = name;
      for (const auto &[name, ordinal] : enumeration.spellings) {
        const auto member = enumeration.members.at(ordinal);
        shape.members.push_back({text(name), text(names.at(member.canonical)), member.code});
      }
      completed.members = shape.members.data();
      completed.count = shape.members.size();
    } else if (branded(type)) {
      const auto &definition = *program_.brand_definitions.at(type.identity);
      completed.kind = type.kind == Type::numeric_brand ? 'N' : 'O';
      completed.module = text(definition.at.filename());
      completed.name = text(definition.name);
      shape.scalar_name = type_name(brand_backing(type));
      completed.backing = text(shape.scalar_name);
    } else {
      completed.kind = 'S';
      shape.scalar_name = type_name(type);
      completed.name = text(shape.scalar_name);
    }
    if (completed.kind != 'S') {
      const auto id = program_.nominal_id(type.kind, type.identity);
      if (id.stable()) {
        shape.defining_key = canonical_octets(id);
        completed.module = text(shape.defining_key);
      }
    }
    return completed;
  }

public:
  DbmrSchemaEmission(const CheckedProgram &program, llvm::Module &module, bool narrow, const Location &at)
      : program_(program), module_(module), narrow_(narrow), at_(at) {}

  template <class Layout>
  llvm::GlobalVariable *emit(const Type &root, Layout layout) {
    add(root, true);
    for (size_t ordinal = 0; ordinal < shapes_.size(); ++ordinal) {
      auto &shape = shapes_[ordinal];
      if (record(shape.type)) {
        const auto &schema = program_.schemas.at(shape.type.identity);
        if (schema.application || schema.native_owner || schema.source->c_data || schema.owner_root_schema ||
            !schema.abstract_parents.empty() || schema.lexical_builder || (!shape.backed && !schema.bits))
          implementation_gap(at_, "DBMR validation for " + schema.source->name);
        for (const auto &field : schema.fields)
          if (field.type.kind == Type::raw_extent || (!shape.backed && field.stores_target()))
            implementation_gap(field.source->at, "DBMR validation for " + type_name(field.type));
      }
      if (shape.type.kind == Type::array) {
        const auto &array = program_.arrays.at(shape.type.identity);
        const auto axis = brand_backing(array.index);
        if (array.application || array.storage != PlaceKind::value || array.element.kind != Type::uint64 ||
            (array.index.kind != Type::uint64 && (array.index.kind != Type::numeric_brand ||
                (axis != Type::uint8 && axis != Type::uint32 && axis != Type::uint64))))
          implementation_gap(at_, "DBMR validation for " + type_name(shape.type));
        shape.axis = add(array.index, false);
        shape.element = add(array.element, false);
      }
      shape.layout = layout(shape.type, shape.backed);
      if (record(shape.type)) describe_record(shape);
    }
    std::vector<cod_llvm_dbmr_shape> completed;
    completed.reserve(shapes_.size());
    for (auto &shape : shapes_) completed.push_back(describe(shape));
    const bool tagged = !shapes_.front().defining_key.empty();
    auto *schema = cod_llvm_emit_dbmr_schema_profile(llvm::wrap(&module_), narrow_ ? 32 : 64,
        completed.data(), completed.size(), completed.size(), tagged);
    if (!schema) throw std::bad_alloc{};
    return llvm::cast<llvm::GlobalVariable>(llvm::unwrap(schema));
  }
};

} // namespace cod::language
