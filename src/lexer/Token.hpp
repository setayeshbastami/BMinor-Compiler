#pragma once

#include "common/SourceLocation.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace bminor {

enum class TokenKind {
    EndOfFile,
    Invalid,

    Identifier,
    IntegerLiteral,
    CharLiteral,
    StringLiteral,
    True,
    False,

    KwArray,
    KwBoolean,
    KwChar,
    KwElse,
    KwFor,
    KwFunction,
    KwIf,
    KwInteger,
    KwPrint,
    KwReturn,
    KwString,
    KwVoid,
    KwWhile,

    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Caret,
    PlusPlus,
    MinusMinus,
    Not,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    EqualEqual,
    NotEqual,
    AndAnd,
    OrOr,
    Assign,

    LeftParen,
    RightParen,
    LeftBracket,
    RightBracket,
    LeftBrace,
    RightBrace,
    Comma,
    Semicolon,
    Colon,

    LineComment,
    BlockComment
};

enum class TokenCategory {
    Keyword,
    TypeName,
    Identifier,
    IntegerLiteral,
    BooleanLiteral,
    CharLiteral,
    StringLiteral,
    Operator,
    Delimiter,
    Comment,
    Invalid,
    EndOfFile
};

struct Token {
    TokenKind kind = TokenKind::EndOfFile;
    std::string lexeme;
    SourceLocation location;
    bool malformed = false;
    std::string decodedText;
    std::int64_t integerValue = 0;

    std::size_t length() const { return lexeme.size(); }
    std::size_t endOffset() const { return location.offset + lexeme.size(); }
    bool is(TokenKind other) const { return kind == other; }
    bool isTrivia() const { return kind == TokenKind::LineComment || kind == TokenKind::BlockComment; }
};

TokenCategory categoryOf(TokenKind kind);
std::string_view tokenKindName(TokenKind kind);
std::string_view tokenSpelling(TokenKind kind);
std::optional<TokenKind> lookupKeyword(std::string_view word);
bool isTypeKeyword(TokenKind kind);
std::string describeToken(const Token& token);
std::string formatTokenForStream(const Token& token);

}
