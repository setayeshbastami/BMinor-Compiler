#pragma once

#include "common/Diagnostics.hpp"
#include "common/SourceFile.hpp"
#include "lexer/Token.hpp"

#include <memory>
#include <string>
#include <vector>

namespace bmtest {

struct LexResult {
    std::shared_ptr<const bminor::SourceFile> source;
    std::vector<bminor::Token> tokens;
    bminor::DiagnosticEngine diagnostics;

    const bminor::Token& token(std::size_t index) const { return tokens.at(index); }
    std::string stream() const;
    std::vector<std::string> messages() const;
    std::vector<std::string> positions() const;
};

LexResult lexText(std::string text);
std::string streamOf(std::string text);

}
