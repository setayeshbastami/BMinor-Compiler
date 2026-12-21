#include "semantic/SymbolTable.hpp"

#include <limits>
#include <unordered_set>

namespace bminor {

SymbolTable::SymbolTable()
    : global_(std::make_unique<Scope>(ScopeKind::Global, "", 0, nullptr)), current_(global_.get()) {
    global_->endOffset = std::numeric_limits<std::size_t>::max();
}

Scope& SymbolTable::enterScope(ScopeKind kind, std::string label, std::size_t startOffset) {
    auto scope = std::make_unique<Scope>(kind, std::move(label), current_->level + 1, current_);
    scope->startOffset = startOffset;
    scope->endOffset = startOffset;
    current_->children.push_back(std::move(scope));
    current_ = current_->children.back().get();
    return *current_;
}

void SymbolTable::exitScope(std::size_t endOffset) {
    if (current_->parent == nullptr) {
        return;
    }
    current_->endOffset = endOffset > current_->startOffset ? endOffset : current_->startOffset;
    current_ = current_->parent;
}

Symbol& SymbolTable::bind(Symbol symbol) {
    return current_->add(std::move(symbol));
}

Symbol* SymbolTable::lookup(std::string_view name) const {
    for (const Scope* scope = current_; scope != nullptr; scope = scope->parent) {
        if (Symbol* symbol = scope->find(name)) {
            return symbol;
        }
    }
    return nullptr;
}

Symbol* SymbolTable::lookupCurrent(std::string_view name) const {
    return current_->find(name);
}

void SymbolTable::link(const Node& node, Symbol& symbol) {
    links_[&node] = &symbol;
}

Symbol* SymbolTable::symbolFor(const Node& node) const {
    auto found = links_.find(&node);
    return found == links_.end() ? nullptr : found->second;
}

const Scope& SymbolTable::innermostScopeAt(std::size_t offset) const {
    const Scope* scope = global_.get();
    bool descended = true;
    while (descended) {
        descended = false;
        for (const auto& child : scope->children) {
            if (child->contains(offset)) {
                scope = child.get();
                descended = true;
                break;
            }
        }
    }
    return *scope;
}

std::vector<const Symbol*> SymbolTable::visibleAt(std::size_t offset) const {
    std::vector<const Symbol*> visible;
    std::unordered_set<std::string> seen;
    for (const Scope* scope = &innermostScopeAt(offset); scope != nullptr; scope = scope->parent) {
        for (const auto& symbol : scope->symbols) {
            if (seen.count(symbol->name) > 0) {
                continue;
            }
            if (symbol->kind == SymbolKind::Function || symbol->location.offset < offset) {
                visible.push_back(symbol.get());
                seen.insert(symbol->name);
            }
        }
    }
    return visible;
}

}
