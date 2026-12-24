#pragma once

#include "intellisense/CompletionContext.hpp"
#include "semantic/SymbolTable.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

struct CompletionItem {
    std::string label;
    std::string kind;
    std::string detail;
    bool matchesExpected = false;
};

struct CompletionResult {
    CompletionContext context;
    TypeRef expectedType;
    std::vector<CompletionItem> items;
};

bool matchesLoosely(std::string_view label, std::string_view typed);

CompletionResult completeAt(const std::vector<Token>& tokens, const SymbolTable& table, std::size_t offset);

}
