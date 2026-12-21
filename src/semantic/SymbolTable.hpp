#pragma once

#include "semantic/Scope.hpp"
#include "semantic/Symbol.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bminor {

class Node;

class SymbolTable {
public:
    SymbolTable();

    Scope& global() { return *global_; }
    const Scope& global() const { return *global_; }
    Scope& current() { return *current_; }
    const Scope& current() const { return *current_; }
    int level() const { return current_->level; }

    Scope& enterScope(ScopeKind kind, std::string label, std::size_t startOffset);
    void exitScope(std::size_t endOffset);

    Symbol& bind(Symbol symbol);
    Symbol* lookup(std::string_view name) const;
    Symbol* lookupCurrent(std::string_view name) const;

    void link(const Node& node, Symbol& symbol);
    Symbol* symbolFor(const Node& node) const;

    const Scope& innermostScopeAt(std::size_t offset) const;
    std::vector<const Symbol*> visibleAt(std::size_t offset) const;

private:
    std::unique_ptr<Scope> global_;
    Scope* current_;
    std::unordered_map<const Node*, Symbol*> links_;
};

}
