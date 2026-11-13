#pragma once

#include "ast/Ast.hpp"
#include "common/Diagnostics.hpp"
#include "common/SourceFile.hpp"
#include "lexer/Token.hpp"

#include <memory>
#include <string>
#include <vector>

namespace bmtest {

struct ParseResult {
    std::shared_ptr<const bminor::SourceFile> source;
    std::vector<bminor::Token> tokens;
    bminor::DiagnosticEngine diagnostics;
    std::unique_ptr<bminor::Program> program;
    std::vector<std::size_t> errorOffsets;

    std::string ast() const;
    std::vector<std::string> errors() const;
    std::size_t syntaxErrorCount() const { return diagnostics.count(bminor::DiagnosticKind::SyntaxError); }
};

ParseResult parseText(std::string text);
std::string bracketed(const bminor::Expr& expression);
std::string expressionShape(const std::string& expression);
std::vector<std::string> errorsOf(std::string text);

}
