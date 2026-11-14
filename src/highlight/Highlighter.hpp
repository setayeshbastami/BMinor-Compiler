#pragma once

#include "ast/Ast.hpp"
#include "common/Diagnostics.hpp"
#include "lexer/Token.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

enum class HighlightClass {
    Plain,
    Keyword,
    TypeName,
    FunctionName,
    Variable,
    Integer,
    String,
    Char,
    Boolean,
    Operator,
    Punctuation,
    Comment,
    Invalid
};

struct HighlightSpan {
    std::size_t offset = 0;
    std::size_t length = 0;
    HighlightClass kind = HighlightClass::Plain;
    bool error = false;
    std::vector<std::string> messages;
};

std::string_view highlightClassName(HighlightClass kind);

std::vector<HighlightSpan> highlightTokens(const std::vector<Token>& tokens, Program* program,
                                           const DiagnosticEngine& diagnostics);

}
