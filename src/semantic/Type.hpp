#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace bminor {

class TypeNode;
class FuncDecl;

enum class TypeKind { Integer, Boolean, Char, String, Void, Array, Function, Error };

struct Type;
using TypeRef = std::shared_ptr<const Type>;

struct Type {
    TypeKind kind = TypeKind::Error;
    TypeRef elementType;
    std::optional<std::int64_t> arraySize;
    TypeRef returnType;
    std::vector<TypeRef> paramTypes;

    bool isError() const { return kind == TypeKind::Error; }
    bool isVoid() const { return kind == TypeKind::Void; }
    bool isArray() const { return kind == TypeKind::Array; }
    bool isFunction() const { return kind == TypeKind::Function; }
    bool isAtomic() const;
};

TypeRef integerType();
TypeRef booleanType();
TypeRef charType();
TypeRef stringType();
TypeRef voidType();
TypeRef errorType();
TypeRef arrayType(TypeRef element, std::optional<std::int64_t> size);
TypeRef functionType(TypeRef result, std::vector<TypeRef> params);

bool sameType(const Type& left, const Type& right);
bool compatible(const Type& left, const Type& right);

std::string typeName(const Type& type);

TypeRef typeFromNode(const TypeNode& node);
TypeRef functionTypeOf(const FuncDecl& function);

}
