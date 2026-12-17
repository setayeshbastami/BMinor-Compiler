#include "lexer/Lexer.hpp"

#include <cstdint>
#include <cstdio>
#include <limits>

namespace bminor {

namespace {

std::size_t expectedUtf8Length(unsigned char lead) {
    if (lead < 0x80) {
        return 1;
    }
    if (lead >= 0xC2 && lead <= 0xDF) {
        return 2;
    }
    if (lead >= 0xE0 && lead <= 0xEF) {
        return 3;
    }
    if (lead >= 0xF0 && lead <= 0xF4) {
        return 4;
    }
    return 0;
}

std::string hexBytes(std::string_view text) {
    std::string result;
    for (char c : text) {
        char buffer[8];
        std::snprintf(buffer, sizeof(buffer), "\\x%02X", static_cast<unsigned>(static_cast<unsigned char>(c)));
        result += buffer;
    }
    return result;
}

std::string printableCharacter(std::string_view text) {
    unsigned char lead = static_cast<unsigned char>(text[0]);
    if (text.size() == 1 && (lead < 0x20 || lead == 0x7F)) {
        return hexBytes(text);
    }
    if (expectedUtf8Length(lead) != text.size()) {
        return hexBytes(text);
    }
    return std::string(text);
}

}

bool isIdentifierStart(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

bool isIdentifierPart(char c) {
    return isIdentifierStart(c) || isDigit(c);
}

bool isWhitespace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

Lexer::Lexer(std::shared_ptr<const SourceFile> source, DiagnosticEngine& diagnostics)
    : source_(std::move(source)), text_(source_->text()), diagnostics_(diagnostics) {}

char Lexer::peek(std::size_t ahead) const {
    std::size_t index = position_ + ahead;
    return index < text_.size() ? text_[index] : '\0';
}

bool Lexer::atLineEnd() const {
    return atEnd() || peek() == '\n' || (peek() == '\r' && peek(1) == '\n');
}

char Lexer::advance() {
    char c = text_[position_++];
    if (c == '\n') {
        ++line_;
        column_ = 1;
    } else if (!isUtf8Continuation(static_cast<unsigned char>(c))) {
        ++column_;
    }
    return c;
}

void Lexer::advanceCodePoint() {
    advance();
    while (!atEnd() && isUtf8Continuation(static_cast<unsigned char>(peek()))) {
        advance();
    }
}

bool Lexer::match(char expected) {
    if (atEnd() || peek() != expected) {
        return false;
    }
    advance();
    return true;
}

void Lexer::skipWhitespace() {
    while (!atEnd() && isWhitespace(peek())) {
        advance();
    }
}

SourceLocation Lexer::currentLocation() const {
    return SourceLocation{source_->sharedName(), line_, column_, position_};
}

void Lexer::report(std::string code, const SourceLocation& location, std::size_t length, std::string message) {
    diagnostics_.report(DiagnosticKind::LexicalError, std::move(code), location, length, std::move(message));
}

Token Lexer::makeToken(TokenKind kind, std::size_t start, const SourceLocation& location) const {
    Token token;
    token.kind = kind;
    token.lexeme = text_.substr(start, position_ - start);
    token.location = location;
    return token;
}

Token Lexer::nextToken() {
    skipWhitespace();
    std::size_t start = position_;
    SourceLocation location = currentLocation();
    if (atEnd()) {
        return makeToken(TokenKind::EndOfFile, start, location);
    }

    char c = peek();
    if (isIdentifierStart(c)) {
        return scanIdentifierOrKeyword(start, location);
    }
    if (isDigit(c)) {
        return scanIntegerLiteral(start, location);
    }
    if (c == '\'') {
        return scanCharLiteral(start, location);
    }
    if (c == '"') {
        return scanStringLiteral(start, location);
    }
    if (c == '/' && peek(1) == '/') {
        return scanLineComment(start, location);
    }
    if (c == '/' && peek(1) == '*') {
        return scanBlockComment(start, location);
    }
    advance();
    return scanOperatorOrDelimiter(start, location, c);
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        tokens.push_back(nextToken());
        if (tokens.back().kind == TokenKind::EndOfFile) {
            break;
        }
    }
    return tokens;
}

Token Lexer::scanIdentifierOrKeyword(std::size_t start, const SourceLocation& location) {
    while (!atEnd() && isIdentifierPart(peek())) {
        advance();
    }
    std::string_view word = std::string_view(text_).substr(start, position_ - start);
    std::optional<TokenKind> keyword = lookupKeyword(word);
    Token token = makeToken(keyword ? *keyword : TokenKind::Identifier, start, location);
    if (!keyword && word.size() > maxIdentifierLength) {
        token.malformed = true;
        report("identifier-too-long", location, word.size(),
               "identifier is longer than the maximum of " + std::to_string(maxIdentifierLength) + " characters");
    }
    return token;
}

Token Lexer::scanIntegerLiteral(std::size_t start, const SourceLocation& location) {
    constexpr std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    std::uint64_t value = 0;
    bool overflow = false;
    while (!atEnd() && isDigit(peek())) {
        std::uint64_t digit = static_cast<std::uint64_t>(advance() - '0');
        if (!overflow && value > (limit - digit) / 10) {
            overflow = true;
        }
        if (!overflow) {
            value = value * 10 + digit;
        }
    }
    Token token = makeToken(TokenKind::IntegerLiteral, start, location);
    if (overflow) {
        token.malformed = true;
        token.integerValue = std::numeric_limits<std::int64_t>::max();
        report("integer-out-of-range", location, token.length(),
               "integer literal " + token.lexeme + " does not fit in a 64-bit signed integer");
    } else {
        token.integerValue = static_cast<std::int64_t>(value);
    }
    return token;
}

char Lexer::readEscapeSequence() {
    char escaped = advance();
    switch (escaped) {
    case 'n':
        return '\n';
    case '0':
        return '\0';
    default:
        return escaped;
    }
}

Token Lexer::scanCharLiteral(std::size_t start, const SourceLocation& location) {
    advance();
    auto unterminated = [&]() {
        Token token = makeToken(TokenKind::CharLiteral, start, location);
        token.malformed = true;
        report("unterminated-char", location, token.length(), "unterminated character literal");
        return token;
    };

    if (atLineEnd()) {
        return unterminated();
    }
    if (peek() == '\'') {
        advance();
        Token token = makeToken(TokenKind::CharLiteral, start, location);
        token.malformed = true;
        report("empty-char", location, token.length(), "empty character literal");
        return token;
    }

    std::string decoded;
    bool nonAscii = false;
    if (peek() == '\\') {
        advance();
        if (atLineEnd()) {
            return unterminated();
        }
        decoded += readEscapeSequence();
    } else {
        std::size_t characterStart = position_;
        nonAscii = static_cast<unsigned char>(peek()) >= 0x80;
        advanceCodePoint();
        decoded = text_.substr(characterStart, position_ - characterStart);
    }

    if (peek() == '\'') {
        advance();
        Token token = makeToken(TokenKind::CharLiteral, start, location);
        token.decodedText = decoded;
        if (nonAscii) {
            token.malformed = true;
            report("non-ascii-char", location, token.length(), "character literal must hold a single ASCII character");
        }
        return token;
    }

    std::size_t scan = position_;
    while (scan < text_.size() && text_[scan] != '\'' && text_[scan] != '\n') {
        ++scan;
    }
    if (scan < text_.size() && text_[scan] == '\'') {
        while (position_ <= scan) {
            advance();
        }
        Token token = makeToken(TokenKind::CharLiteral, start, location);
        token.malformed = true;
        token.decodedText = decoded;
        report("multi-char-literal", location, token.length(), "character literal must contain exactly one character");
        return token;
    }
    return unterminated();
}

Token Lexer::scanStringLiteral(std::size_t start, const SourceLocation& location) {
    advance();
    std::string decoded;
    bool terminated = false;
    while (!atLineEnd()) {
        char c = peek();
        if (c == '"') {
            advance();
            terminated = true;
            break;
        }
        if (c == '\\') {
            advance();
            if (atLineEnd()) {
                break;
            }
            decoded += readEscapeSequence();
        } else {
            decoded += advance();
        }
    }

    Token token = makeToken(TokenKind::StringLiteral, start, location);
    token.decodedText = decoded;
    if (!terminated) {
        token.malformed = true;
        report("unterminated-string", location, token.length(), "unterminated string literal");
    } else if (decoded.size() > maxStringLength) {
        token.malformed = true;
        report("string-too-long", location, token.length(),
               "string literal is longer than the maximum of " + std::to_string(maxStringLength) + " characters");
    }
    return token;
}

Token Lexer::scanLineComment(std::size_t start, const SourceLocation& location) {
    while (!atLineEnd()) {
        advance();
    }
    return makeToken(TokenKind::LineComment, start, location);
}

Token Lexer::scanBlockComment(std::size_t start, const SourceLocation& location) {
    advance();
    advance();
    while (!atEnd()) {
        if (peek() == '*' && peek(1) == '/') {
            advance();
            advance();
            return makeToken(TokenKind::BlockComment, start, location);
        }
        advance();
    }
    Token token = makeToken(TokenKind::BlockComment, start, location);
    token.malformed = true;
    report("unterminated-comment", location, 2, "unterminated block comment");
    return token;
}

Token Lexer::scanInvalidCharacter(std::size_t start, const SourceLocation& location, char first) {
    if (static_cast<unsigned char>(first) >= 0x80) {
        while (!atEnd() && isUtf8Continuation(static_cast<unsigned char>(peek()))) {
            advance();
        }
    }
    Token token = makeToken(TokenKind::Invalid, start, location);
    token.malformed = true;
    std::string message = "invalid character '" + printableCharacter(token.lexeme) + "'";
    if (first == '&') {
        message += ", did you mean '&&'";
    } else if (first == '|') {
        message += ", did you mean '||'";
    }
    report("unrecognized-character", location, 1, message);
    return token;
}

Token Lexer::scanOperatorOrDelimiter(std::size_t start, const SourceLocation& location, char first) {
    TokenKind kind;
    switch (first) {
    case '+': kind = match('+') ? TokenKind::PlusPlus : TokenKind::Plus; break;
    case '-': kind = match('-') ? TokenKind::MinusMinus : TokenKind::Minus; break;
    case '*': kind = TokenKind::Star; break;
    case '/': kind = TokenKind::Slash; break;
    case '%': kind = TokenKind::Percent; break;
    case '^': kind = TokenKind::Caret; break;
    case '<': kind = match('=') ? TokenKind::LessEqual : TokenKind::Less; break;
    case '>': kind = match('=') ? TokenKind::GreaterEqual : TokenKind::Greater; break;
    case '=': kind = match('=') ? TokenKind::EqualEqual : TokenKind::Assign; break;
    case '!': kind = match('=') ? TokenKind::NotEqual : TokenKind::Not; break;
    case '&':
        if (!match('&')) {
            return scanInvalidCharacter(start, location, first);
        }
        kind = TokenKind::AndAnd;
        break;
    case '|':
        if (!match('|')) {
            return scanInvalidCharacter(start, location, first);
        }
        kind = TokenKind::OrOr;
        break;
    case '(': kind = TokenKind::LeftParen; break;
    case ')': kind = TokenKind::RightParen; break;
    case '[': kind = TokenKind::LeftBracket; break;
    case ']': kind = TokenKind::RightBracket; break;
    case '{': kind = TokenKind::LeftBrace; break;
    case '}': kind = TokenKind::RightBrace; break;
    case ',': kind = TokenKind::Comma; break;
    case ';': kind = TokenKind::Semicolon; break;
    case ':': kind = TokenKind::Colon; break;
    default:
        return scanInvalidCharacter(start, location, first);
    }
    return makeToken(kind, start, location);
}

}
