#include "semantic/Scope.hpp"

namespace bminor {

std::string_view scopeKindName(ScopeKind kind) {
    switch (kind) {
    case ScopeKind::Global:
        return "Global Scope";
    case ScopeKind::Function:
        return "Function Scope";
    case ScopeKind::Block:
        break;
    }
    return "Block Scope";
}

Scope::Scope(ScopeKind scopeKind, std::string scopeLabel, int scopeLevel, Scope* parentScope)
    : kind(scopeKind), label(std::move(scopeLabel)), level(scopeLevel), parent(parentScope) {}

Symbol* Scope::find(std::string_view name) const {
    auto found = byName_.find(std::string(name));
    return found == byName_.end() ? nullptr : found->second;
}

Symbol& Scope::add(Symbol symbol) {
    symbol.scope = this;
    symbols.push_back(std::make_unique<Symbol>(std::move(symbol)));
    Symbol& added = *symbols.back();
    byName_.emplace(added.name, &added);
    return added;
}

std::string scopeTitle(const Scope& scope) {
    std::string title(scopeKindName(scope.kind));
    return scope.label.empty() ? title : title + " [" + scope.label + "]";
}

}
