#include "semantic/Symbol.hpp"

#include "semantic/Scope.hpp"

namespace bminor {

std::string_view symbolKindName(SymbolKind kind) {
    switch (kind) {
    case SymbolKind::Function:
        return "function";
    case SymbolKind::Parameter:
        return "parameter";
    case SymbolKind::Variable:
        break;
    }
    return "variable";
}

bool Symbol::isGlobal() const {
    return scope != nullptr && scope->kind == ScopeKind::Global;
}

}
