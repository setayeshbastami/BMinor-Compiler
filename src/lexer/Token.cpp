#include "lexer/Token.hpp"

#include <array>

namespace bminor {

namespace {

struct KeywordEntry {
    std::string_view text;
    TokenKind kind;
};

constexpr std::array<KeywordEntry, 15> keywordTable{{
    {"array", TokenKind::KwArray},
    {"boolean", TokenKind::KwBoolean},
    {"char", TokenKind::KwChar},
    {"else", TokenKind::KwElse},
    {"false", TokenKind::False},
    {"for", TokenKind::KwFor},
    {"function", TokenKind::KwFunction},
    {"if", TokenKind::KwIf},
    {"integer", TokenKind::KwInteger},
    {"print", TokenKind::KwPrint},
    {"return", TokenKind::KwReturn},
    {"string", TokenKind::KwString},
    {"true", TokenKind::True},
    {"void", TokenKind::KwVoid},
    {"while", TokenKind::KwWhile},
}};

std::string escapeForDisplay(std::string_view text) {
    std::string result;
    for (char c : text) {
        switch (c) {
        case '\n':
            result += "\\n";
            break;
        case '\r':
            result += "\\r";
            break;
        case '\t':
            result += "\\t";
            break;
        default:
            result += c;
        }
    }
    return result;
}

}

TokenCategory categoryOf(TokenKind kind) {
    switch (kind) {
    case TokenKind::EndOfFile:
        return TokenCategory::EndOfFile;
    case TokenKind::Invalid:
        return TokenCategory::Invalid;
    case TokenKind::Identifier:
        return TokenCategory::Identifier;
    case TokenKind::IntegerLiteral:
        return TokenCategory::IntegerLiteral;
    case TokenKind::CharLiteral:
        return TokenCategory::CharLiteral;
    case TokenKind::StringLiteral:
        return TokenCategory::StringLiteral;
    case TokenKind::True:
    case TokenKind::False:
        return TokenCategory::BooleanLiteral;
    case TokenKind::KwBoolean:
    case TokenKind::KwChar:
    case TokenKind::KwInteger:
    case TokenKind::KwString:
    case TokenKind::KwVoid:
        return TokenCategory::TypeName;
    case TokenKind::KwArray:
    case TokenKind::KwElse:
    case TokenKind::KwFor:
    case TokenKind::KwFunction:
    case TokenKind::KwIf:
    case TokenKind::KwPrint:
    case TokenKind::KwReturn:
    case TokenKind::KwWhile:
        return TokenCategory::Keyword;
    case TokenKind::LeftParen:
    case TokenKind::RightParen:
    case TokenKind::LeftBracket:
    case TokenKind::RightBracket:
    case TokenKind::LeftBrace:
    case TokenKind::RightBrace:
    case TokenKind::Comma:
    case TokenKind::Semicolon:
    case TokenKind::Colon:
        return TokenCategory::Delimiter;
    case TokenKind::LineComment:
    case TokenKind::BlockComment:
        return TokenCategory::Comment;
    default:
        return TokenCategory::Operator;
    }
}

std::string_view tokenKindName(TokenKind kind) {
    switch (kind) {
    case TokenKind::EndOfFile: return "EOF";
    case TokenKind::Invalid: return "INVALID";
    case TokenKind::Identifier: return "IDENT";
    case TokenKind::IntegerLiteral: return "INT";
    case TokenKind::CharLiteral: return "CHAR";
    case TokenKind::StringLiteral: return "STRING";
    case TokenKind::True:
    case TokenKind::False: return "BOOL";
    case TokenKind::LeftParen: return "LPAREN";
    case TokenKind::RightParen: return "RPAREN";
    case TokenKind::LeftBracket: return "LBRACKET";
    case TokenKind::RightBracket: return "RBRACKET";
    case TokenKind::LeftBrace: return "LBRACE";
    case TokenKind::RightBrace: return "RBRACE";
    case TokenKind::Comma: return "COMMA";
    case TokenKind::Semicolon: return "SEMI";
    case TokenKind::Colon: return "COLON";
    case TokenKind::Assign: return "ASSIGN";
    case TokenKind::LineComment:
    case TokenKind::BlockComment: return "COMMENT";
    default:
        break;
    }
    return categoryOf(kind) == TokenCategory::Operator ? "OP" : "KW";
}

std::string_view tokenSpelling(TokenKind kind) {
    for (const KeywordEntry& entry : keywordTable) {
        if (entry.kind == kind) {
            return entry.text;
        }
    }
    switch (kind) {
    case TokenKind::Plus: return "+";
    case TokenKind::Minus: return "-";
    case TokenKind::Star: return "*";
    case TokenKind::Slash: return "/";
    case TokenKind::Percent: return "%";
    case TokenKind::Caret: return "^";
    case TokenKind::PlusPlus: return "++";
    case TokenKind::MinusMinus: return "--";
    case TokenKind::Not: return "!";
    case TokenKind::Less: return "<";
    case TokenKind::LessEqual: return "<=";
    case TokenKind::Greater: return ">";
    case TokenKind::GreaterEqual: return ">=";
    case TokenKind::EqualEqual: return "==";
    case TokenKind::NotEqual: return "!=";
    case TokenKind::AndAnd: return "&&";
    case TokenKind::OrOr: return "||";
    case TokenKind::Assign: return "=";
    case TokenKind::LeftParen: return "(";
    case TokenKind::RightParen: return ")";
    case TokenKind::LeftBracket: return "[";
    case TokenKind::RightBracket: return "]";
    case TokenKind::LeftBrace: return "{";
    case TokenKind::RightBrace: return "}";
    case TokenKind::Comma: return ",";
    case TokenKind::Semicolon: return ";";
    case TokenKind::Colon: return ":";
    case TokenKind::Identifier: return "identifier";
    case TokenKind::IntegerLiteral: return "integer literal";
    case TokenKind::CharLiteral: return "character literal";
    case TokenKind::StringLiteral: return "string literal";
    case TokenKind::LineComment:
    case TokenKind::BlockComment: return "comment";
    case TokenKind::Invalid: return "invalid token";
    case TokenKind::EndOfFile: return "end of file";
    default:
        return "token";
    }
}

std::optional<TokenKind> lookupKeyword(std::string_view word) {
    for (const KeywordEntry& entry : keywordTable) {
        if (entry.text == word) {
            return entry.kind;
        }
    }
    return std::nullopt;
}

bool isTypeKeyword(TokenKind kind) {
    return categoryOf(kind) == TokenCategory::TypeName;
}

std::string describeToken(const Token& token) {
    switch (token.kind) {
    case TokenKind::EndOfFile:
        return "end of file";
    case TokenKind::Identifier:
        return "identifier '" + token.lexeme + "'";
    case TokenKind::IntegerLiteral:
    case TokenKind::CharLiteral:
    case TokenKind::StringLiteral:
        return std::string(tokenSpelling(token.kind)) + " " + escapeForDisplay(token.lexeme);
    default:
        break;
    }
    if (categoryOf(token.kind) == TokenCategory::Keyword || categoryOf(token.kind) == TokenCategory::TypeName) {
        return "keyword '" + token.lexeme + "'";
    }
    return "'" + escapeForDisplay(token.lexeme) + "'";
}

std::string formatTokenForStream(const Token& token) {
    std::string name(tokenKindName(token.kind));
    switch (token.kind) {
    case TokenKind::EndOfFile:
    case TokenKind::LeftParen:
    case TokenKind::RightParen:
    case TokenKind::LeftBracket:
    case TokenKind::RightBracket:
    case TokenKind::LeftBrace:
    case TokenKind::RightBrace:
    case TokenKind::Comma:
    case TokenKind::Semicolon:
    case TokenKind::Colon:
    case TokenKind::Assign:
        return name;
    case TokenKind::Invalid:
        return name + "('" + escapeForDisplay(token.lexeme) + "')";
    default:
        return name + "(" + escapeForDisplay(token.lexeme) + ")";
    }
}

}
