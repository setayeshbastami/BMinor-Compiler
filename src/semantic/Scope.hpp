#pragma once

#include "semantic/Symbol.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bminor {

enum class ScopeKind { Global, Function, Block };

std::string_view scopeKindName(ScopeKind kind);

struct NameUse {
    SourceLocation location;
    const Symbol* symbol = nullptr;
    bool isCall = false;
};

class Scope {
public:
    Scope(ScopeKind scopeKind, std::string scopeLabel, int scopeLevel, Scope* parentScope);

    Symbol* find(std::string_view name) const;
    Symbol& add(Symbol symbol);
    bool contains(std::size_t offset) const { return startOffset <= offset && offset < endOffset; }

    ScopeKind kind;
    std::string label;
    int level;
    Scope* parent;
    std::size_t startOffset = 0;
    std::size_t endOffset = 0;
    std::vector<std::unique_ptr<Symbol>> symbols;
    std::vector<std::unique_ptr<Scope>> children;
    std::vector<NameUse> uses;

private:
    std::unordered_map<std::string, Symbol*> byName_;
};

std::string scopeTitle(const Scope& scope);

}
