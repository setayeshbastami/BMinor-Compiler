#pragma once

#include "ast/Ast.hpp"
#include "lexer/Token.hpp"
#include "semantic/SymbolTable.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace bminor {

struct HoverResult {
    std::string name;
    const Symbol* symbol = nullptr;
};

HoverResult hoverAt(const std::vector<Token>& tokens, Program& program, const SymbolTable& table, std::size_t offset);

std::string signatureOf(const Symbol& symbol);

}
