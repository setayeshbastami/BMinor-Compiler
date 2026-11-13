#include "support/LexHelpers.hpp"

#include "lexer/Lexer.hpp"

namespace bmtest {

std::string LexResult::stream() const {
    std::string text;
    for (const bminor::Token& token : tokens) {
        if (!text.empty()) {
            text += ' ';
        }
        text += bminor::formatTokenForStream(token);
    }
    return text;
}

std::vector<std::string> LexResult::messages() const {
    std::vector<std::string> result;
    for (const bminor::Diagnostic& diagnostic : diagnostics.sortedByPosition()) {
        result.push_back(diagnostic.message);
    }
    return result;
}

std::vector<std::string> LexResult::positions() const {
    std::vector<std::string> result;
    for (const bminor::Token& token : tokens) {
        result.push_back(token.location.lineColumn());
    }
    return result;
}

LexResult lexText(std::string text) {
    LexResult result;
    result.source = bminor::SourceFile::fromString("test.bminor", std::move(text));
    bminor::Lexer lexer(result.source, result.diagnostics);
    result.tokens = lexer.tokenize();
    return result;
}

std::string streamOf(std::string text) {
    return lexText(std::move(text)).stream();
}

}
