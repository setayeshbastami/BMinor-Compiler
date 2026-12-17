#pragma once

#include "common/Diagnostics.hpp"
#include "common/SourceFile.hpp"
#include "lexer/Token.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace bminor {

constexpr std::size_t maxIdentifierLength = 256;
constexpr std::size_t maxStringLength = 256;

class Lexer {
public:
    Lexer(std::shared_ptr<const SourceFile> source, DiagnosticEngine& diagnostics);

    Token nextToken();
    std::vector<Token> tokenize();

private:
    bool atEnd() const { return position_ >= text_.size(); }
    char peek(std::size_t ahead = 0) const;
    bool atLineEnd() const;
    char advance();
    void advanceCodePoint();
    bool match(char expected);
    void skipWhitespace();
    SourceLocation currentLocation() const;

    Token makeToken(TokenKind kind, std::size_t start, const SourceLocation& location) const;
    Token scanIdentifierOrKeyword(std::size_t start, const SourceLocation& location);
    Token scanIntegerLiteral(std::size_t start, const SourceLocation& location);
    Token scanCharLiteral(std::size_t start, const SourceLocation& location);
    Token scanStringLiteral(std::size_t start, const SourceLocation& location);
    Token scanLineComment(std::size_t start, const SourceLocation& location);
    Token scanBlockComment(std::size_t start, const SourceLocation& location);
    Token scanInvalidCharacter(std::size_t start, const SourceLocation& location, char first);
    Token scanOperatorOrDelimiter(std::size_t start, const SourceLocation& location, char first);
    char readEscapeSequence();
    void report(std::string code, const SourceLocation& location, std::size_t length, std::string message);

    std::shared_ptr<const SourceFile> source_;
    const std::string& text_;
    DiagnosticEngine& diagnostics_;
    std::size_t position_ = 0;
    int line_ = 1;
    int column_ = 1;
};

bool isIdentifierStart(char c);
bool isIdentifierPart(char c);
bool isDigit(char c);
bool isWhitespace(char c);

}
