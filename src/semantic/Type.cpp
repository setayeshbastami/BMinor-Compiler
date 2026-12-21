#include "semantic/Type.hpp"

#include "ast/Ast.hpp"

namespace bminor {

namespace {

TypeRef makeSimple(TypeKind kind) {
    auto type = std::make_shared<Type>();
    type->kind = kind;
    return type;
}

TypeRef orError(TypeRef type) {
    return type ? type : errorType();
}

}

bool Type::isAtomic() const {
    return kind == TypeKind::Integer || kind == TypeKind::Boolean || kind == TypeKind::Char ||
           kind == TypeKind::String;
}

TypeRef integerType() {
    static const TypeRef type = makeSimple(TypeKind::Integer);
    return type;
}

TypeRef booleanType() {
    static const TypeRef type = makeSimple(TypeKind::Boolean);
    return type;
}

TypeRef charType() {
    static const TypeRef type = makeSimple(TypeKind::Char);
    return type;
}

TypeRef stringType() {
    static const TypeRef type = makeSimple(TypeKind::String);
    return type;
}

TypeRef voidType() {
    static const TypeRef type = makeSimple(TypeKind::Void);
    return type;
}

TypeRef errorType() {
    static const TypeRef type = makeSimple(TypeKind::Error);
    return type;
}

TypeRef arrayType(TypeRef element, std::optional<std::int64_t> size) {
    auto type = std::make_shared<Type>();
    type->kind = TypeKind::Array;
    type->elementType = orError(std::move(element));
    type->arraySize = size;
    return type;
}

TypeRef functionType(TypeRef result, std::vector<TypeRef> params) {
    auto type = std::make_shared<Type>();
    type->kind = TypeKind::Function;
    type->returnType = orError(std::move(result));
    for (TypeRef& param : params) {
        type->paramTypes.push_back(orError(std::move(param)));
    }
    return type;
}

std::string typeName(const Type& type) {
    switch (type.kind) {
    case TypeKind::Integer:
        return "integer";
    case TypeKind::Boolean:
        return "boolean";
    case TypeKind::Char:
        return "char";
    case TypeKind::String:
        return "string";
    case TypeKind::Void:
        return "void";
    case TypeKind::Array: {
        std::string text = "array [";
        if (type.arraySize) {
            text += std::to_string(*type.arraySize);
        }
        return text + "] " + typeName(*type.elementType);
    }
    case TypeKind::Function: {
        std::string text = "(";
        for (std::size_t i = 0; i < type.paramTypes.size(); ++i) {
            text += (i == 0 ? "" : ", ") + typeName(*type.paramTypes[i]);
        }
        return text + ") -> " + typeName(*type.returnType);
    }
    case TypeKind::Error:
        break;
    }
    return "<error>";
}

bool sameType(const Type& left, const Type& right) {
    if (left.kind != right.kind) {
        return false;
    }
    if (left.kind == TypeKind::Array) {
        return sameType(*left.elementType, *right.elementType);
    }
    if (left.kind == TypeKind::Function) {
        if (left.paramTypes.size() != right.paramTypes.size()) {
            return false;
        }
        for (std::size_t i = 0; i < left.paramTypes.size(); ++i) {
            if (!sameType(*left.paramTypes[i], *right.paramTypes[i])) {
                return false;
            }
        }
        return sameType(*left.returnType, *right.returnType);
    }
    return true;
}

bool compatible(const Type& left, const Type& right) {
    return left.isError() || right.isError() || sameType(left, right);
}

TypeRef typeFromNode(const TypeNode& node) {
    if (const auto* primitive = dynamic_cast<const PrimitiveType*>(&node)) {
        switch (primitive->kind) {
        case PrimitiveKind::Integer:
            return integerType();
        case PrimitiveKind::Boolean:
            return booleanType();
        case PrimitiveKind::Char:
            return charType();
        case PrimitiveKind::String:
            return stringType();
        case PrimitiveKind::Void:
            return voidType();
        }
        return errorType();
    }
    if (const auto* array = dynamic_cast<const ArrayType*>(&node)) {
        if (array->elementType == nullptr) {
            return errorType();
        }
        TypeRef element = typeFromNode(*array->elementType);
        if (element->isError()) {
            return errorType();
        }
        std::optional<std::int64_t> size;
        if (const auto* literal = dynamic_cast<const IntegerLiteral*>(array->size.get())) {
            size = literal->value;
        }
        return arrayType(element, size);
    }
    return errorType();
}

TypeRef functionTypeOf(const FuncDecl& function) {
    TypeRef result = function.returnType ? typeFromNode(*function.returnType) : errorType();
    std::vector<TypeRef> params;
    for (const auto& param : function.params) {
        params.push_back(param && param->declaredType ? typeFromNode(*param->declaredType) : errorType());
    }
    return functionType(result, params);
}

}
