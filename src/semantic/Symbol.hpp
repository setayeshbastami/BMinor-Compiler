#pragma once

#include "common/SourceLocation.hpp"
#include "semantic/Type.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

class Node;
class Scope;

enum class SymbolKind { Variable, Function, Parameter };

std::string_view symbolKindName(SymbolKind kind);

struct Symbol {
    std::string name;
    SymbolKind kind = SymbolKind::Variable;
    TypeRef type;
    Scope* scope = nullptr;
    SourceLocation location;
    std::optional<SourceLocation> prototypeLocation;
    bool isDefined = true;
    const Node* declaration = nullptr;
    std::vector<SourceLocation> references;
    bool isInitialized = false;
    bool isUsed = false;

    bool isGlobal() const;
    bool isPrototypeOnly() const { return kind == SymbolKind::Function && !isDefined; }
};

}
