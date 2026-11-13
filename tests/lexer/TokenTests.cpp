#include "framework/TestFramework.hpp"
#include "lexer/Token.hpp"
#include "lexer/TokenPrinter.hpp"
#include "support/LexHelpers.hpp"

#include <sstream>

using bminor::Token;
using bminor::TokenCategory;
using bminor::TokenKind;

namespace {

Token makeToken(TokenKind kind, std::string lexeme) {
    Token token;
    token.kind = kind;
    token.lexeme = std::move(lexeme);
    return token;
}

}

TEST_CASE("token", "keyword lookup") {
    CHECK(bminor::lookupKeyword("while") == TokenKind::KwWhile);
    CHECK(bminor::lookupKeyword("true") == TokenKind::True);
    CHECK_FALSE(bminor::lookupKeyword("whilst").has_value());
    CHECK_FALSE(bminor::lookupKeyword("").has_value());
    CHECK_FALSE(bminor::lookupKeyword("Int").has_value());
}

TEST_CASE("token", "type keywords") {
    CHECK(bminor::isTypeKeyword(TokenKind::KwInteger));
    CHECK(bminor::isTypeKeyword(TokenKind::KwVoid));
    CHECK_FALSE(bminor::isTypeKeyword(TokenKind::KwArray));
    CHECK_FALSE(bminor::isTypeKeyword(TokenKind::KwFunction));
    CHECK_FALSE(bminor::isTypeKeyword(TokenKind::Identifier));
}

TEST_CASE("token", "categories") {
    CHECK_EQ(bminor::categoryOf(TokenKind::Plus), TokenCategory::Operator);
    CHECK_EQ(bminor::categoryOf(TokenKind::Assign), TokenCategory::Operator);
    CHECK_EQ(bminor::categoryOf(TokenKind::OrOr), TokenCategory::Operator);
    CHECK_EQ(bminor::categoryOf(TokenKind::Colon), TokenCategory::Delimiter);
    CHECK_EQ(bminor::categoryOf(TokenKind::LineComment), TokenCategory::Comment);
    CHECK_EQ(bminor::categoryOf(TokenKind::BlockComment), TokenCategory::Comment);
    CHECK_EQ(bminor::categoryOf(TokenKind::Invalid), TokenCategory::Invalid);
    CHECK_EQ(bminor::categoryOf(TokenKind::EndOfFile), TokenCategory::EndOfFile);
    CHECK_EQ(bminor::categoryOf(TokenKind::CharLiteral), TokenCategory::CharLiteral);
}

TEST_CASE("token", "kind names used in the token stream") {
    CHECK_EQ(bminor::tokenKindName(TokenKind::Identifier), "IDENT");
    CHECK_EQ(bminor::tokenKindName(TokenKind::KwIf), "KW");
    CHECK_EQ(bminor::tokenKindName(TokenKind::KwInteger), "KW");
    CHECK_EQ(bminor::tokenKindName(TokenKind::LessEqual), "OP");
    CHECK_EQ(bminor::tokenKindName(TokenKind::Semicolon), "SEMI");
    CHECK_EQ(bminor::tokenKindName(TokenKind::False), "BOOL");
}

TEST_CASE("token", "spellings") {
    CHECK_EQ(bminor::tokenSpelling(TokenKind::LessEqual), "<=");
    CHECK_EQ(bminor::tokenSpelling(TokenKind::KwFunction), "function");
    CHECK_EQ(bminor::tokenSpelling(TokenKind::RightBrace), "}");
    CHECK_EQ(bminor::tokenSpelling(TokenKind::Identifier), "identifier");
    CHECK_EQ(bminor::tokenSpelling(TokenKind::EndOfFile), "end of file");
}

TEST_CASE("token", "descriptions used in error messages") {
    CHECK_EQ(bminor::describeToken(makeToken(TokenKind::Identifier, "count")), "identifier 'count'");
    CHECK_EQ(bminor::describeToken(makeToken(TokenKind::KwReturn, "return")), "keyword 'return'");
    CHECK_EQ(bminor::describeToken(makeToken(TokenKind::KwChar, "char")), "keyword 'char'");
    CHECK_EQ(bminor::describeToken(makeToken(TokenKind::Semicolon, ";")), "';'");
    CHECK_EQ(bminor::describeToken(makeToken(TokenKind::IntegerLiteral, "42")), "integer literal 42");
    CHECK_EQ(bminor::describeToken(makeToken(TokenKind::StringLiteral, "\"a\nb\"")), "string literal \"a\\nb\"");
    CHECK_EQ(bminor::describeToken(makeToken(TokenKind::EndOfFile, "")), "end of file");
}

TEST_CASE("token", "stream formatting escapes line breaks") {
    CHECK_EQ(bminor::formatTokenForStream(makeToken(TokenKind::BlockComment, "/*\r\n\t*/")), "COMMENT(/*\\r\\n\\t*/)");
    CHECK_EQ(bminor::formatTokenForStream(makeToken(TokenKind::Invalid, "@")), "INVALID('@')");
    CHECK_EQ(bminor::formatTokenForStream(makeToken(TokenKind::Comma, ",")), "COMMA");
}

TEST_CASE("token", "trivia and lengths") {
    Token comment = makeToken(TokenKind::LineComment, "// x");
    comment.location.offset = 10;
    CHECK(comment.isTrivia());
    CHECK_EQ(comment.length(), std::size_t{4});
    CHECK_EQ(comment.endOffset(), std::size_t{14});
    CHECK_FALSE(makeToken(TokenKind::Identifier, "x").isTrivia());
}

TEST_CASE("token", "token stream printer aligns locations and marks errors") {
    auto result = bmtest::lexText("x\n  @");
    std::ostringstream out;
    bminor::printTokenStream(out, result.tokens);
    CHECK_EQ(out.str(), "test.bminor:1:1  IDENT(x)\n"
                        "test.bminor:2:3  INVALID('@')  [error]\n"
                        "test.bminor:2:4  EOF\n");
}
