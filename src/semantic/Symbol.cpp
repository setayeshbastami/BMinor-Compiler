#include "semantic/Symbol.hpp"

#include "ast/Ast.hpp"
#include "semantic/Scope.hpp"

#include <algorithm>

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

bool Symbol::hasBrokenHeader() const {
    const auto* function = dynamic_cast<const FuncDecl*>(declaration);
    return function != nullptr && function->hasBrokenHeader;
}

bool Symbol::isVisibleAt(std::size_t offset) const {
    if (kind == SymbolKind::Function && isGlobal()) {
        return true;
    }
    return std::max(location.offset, visibleFrom) < offset;
}

}
