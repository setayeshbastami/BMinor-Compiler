#include "framework/TestFramework.hpp"
#include "lexer/Lexer.hpp"
#include "support/LexHelpers.hpp"

#include <cstdint>
#include <limits>

using bminor::TokenCategory;
using bminor::TokenKind;
using bmtest::lexText;
using bmtest::streamOf;

TEST_CASE("lexer", "empty input gives only end of file") {
    auto result = lexText("");
    REQUIRE_EQ(result.tokens.size(), std::size_t{1});
    CHECK(result.token(0).is(TokenKind::EndOfFile));
    CHECK_EQ(result.token(0).location.lineColumn(), "1:1");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "whitespace only input") {
    auto result = lexText("  \t\r\n\n   ");
    REQUIRE_EQ(result.tokens.size(), std::size_t{1});
    CHECK_EQ(result.token(0).location.lineColumn(), "3:4");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "end of file is returned again after the end") {
    auto source = bminor::SourceFile::fromString("t", "x");
    bminor::DiagnosticEngine diagnostics;
    bminor::Lexer lexer(source, diagnostics);
    CHECK(lexer.nextToken().is(TokenKind::Identifier));
    CHECK(lexer.nextToken().is(TokenKind::EndOfFile));
    CHECK(lexer.nextToken().is(TokenKind::EndOfFile));
}

TEST_CASE("lexer", "every keyword is recognised") {
    const std::pair<const char*, TokenKind> keywords[] = {
        {"array", TokenKind::KwArray},       {"boolean", TokenKind::KwBoolean}, {"char", TokenKind::KwChar},
        {"else", TokenKind::KwElse},         {"false", TokenKind::False},       {"for", TokenKind::KwFor},
        {"function", TokenKind::KwFunction}, {"if", TokenKind::KwIf},           {"integer", TokenKind::KwInteger},
        {"print", TokenKind::KwPrint},       {"return", TokenKind::KwReturn},   {"string", TokenKind::KwString},
        {"true", TokenKind::True},           {"void", TokenKind::KwVoid},       {"while", TokenKind::KwWhile},
    };
    for (const auto& [text, kind] : keywords) {
        auto result = lexText(text);
        REQUIRE_EQ(result.tokens.size(), std::size_t{2});
        CHECK_EQ(result.token(0).kind, kind);
        CHECK_EQ(result.token(0).lexeme, std::string(text));
        CHECK_FALSE(result.diagnostics.hasErrors());
    }
}

TEST_CASE("lexer", "keyword categories") {
    CHECK_EQ(streamOf("if else for while return print function array"),
             "KW(if) KW(else) KW(for) KW(while) KW(return) KW(print) KW(function) KW(array) EOF");
    CHECK_EQ(streamOf("integer boolean char string void"),
             "KW(integer) KW(boolean) KW(char) KW(string) KW(void) EOF");
    CHECK_EQ(streamOf("true false"), "BOOL(true) BOOL(false) EOF");
    auto result = lexText("integer if true");
    CHECK_EQ(bminor::categoryOf(result.token(0).kind), TokenCategory::TypeName);
    CHECK_EQ(bminor::categoryOf(result.token(1).kind), TokenCategory::Keyword);
    CHECK_EQ(bminor::categoryOf(result.token(2).kind), TokenCategory::BooleanLiteral);
}

TEST_CASE("lexer", "keyword priority does not swallow longer identifiers") {
    CHECK_EQ(streamOf("iff if_ _if returnx integer2 forx whiles truex falsey"),
             "IDENT(iff) IDENT(if_) IDENT(_if) IDENT(returnx) IDENT(integer2) IDENT(forx) IDENT(whiles) "
             "IDENT(truex) IDENT(falsey) EOF");
}

TEST_CASE("lexer", "keywords are case sensitive") {
    CHECK_EQ(streamOf("If RETURN True Integer"), "IDENT(If) IDENT(RETURN) IDENT(True) IDENT(Integer) EOF");
}

TEST_CASE("lexer", "identifier shapes") {
    CHECK_EQ(streamOf("x _ __a1 a_b_9 CamelCase z9z"),
             "IDENT(x) IDENT(_) IDENT(__a1) IDENT(a_b_9) IDENT(CamelCase) IDENT(z9z) EOF");
}

TEST_CASE("lexer", "identifier length limit") {
    auto ok = lexText(std::string(256, 'a'));
    CHECK(ok.token(0).is(TokenKind::Identifier));
    CHECK_FALSE(ok.token(0).malformed);
    CHECK_FALSE(ok.diagnostics.hasErrors());

    auto tooLong = lexText(std::string(257, 'b') + " x");
    CHECK(tooLong.token(0).is(TokenKind::Identifier));
    CHECK(tooLong.token(0).malformed);
    CHECK_EQ(tooLong.token(0).length(), std::size_t{257});
    CHECK(tooLong.token(1).is(TokenKind::Identifier));
    REQUIRE_EQ(tooLong.diagnostics.count(), std::size_t{1});
    CHECK_CONTAINS(tooLong.messages()[0], "longer than the maximum of 256");
}

TEST_CASE("lexer", "integer literals and their values") {
    auto result = lexText("0 7 42 007 1000000");
    CHECK_EQ(result.stream(), "INT(0) INT(7) INT(42) INT(007) INT(1000000) EOF");
    CHECK_EQ(result.token(0).integerValue, std::int64_t{0});
    CHECK_EQ(result.token(2).integerValue, std::int64_t{42});
    CHECK_EQ(result.token(3).integerValue, std::int64_t{7});
    CHECK_EQ(result.token(4).integerValue, std::int64_t{1000000});
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "largest integer is accepted") {
    auto result = lexText("9223372036854775807");
    CHECK_EQ(result.token(0).integerValue, std::numeric_limits<std::int64_t>::max());
    CHECK_FALSE(result.token(0).malformed);
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "integer overflow is reported") {
    auto result = lexText("9223372036854775808 99999999999999999999999 1");
    CHECK(result.token(0).malformed);
    CHECK(result.token(1).malformed);
    CHECK_FALSE(result.token(2).malformed);
    CHECK_EQ(result.token(2).integerValue, std::int64_t{1});
    REQUIRE_EQ(result.diagnostics.count(), std::size_t{2});
    CHECK_CONTAINS(result.messages()[0], "does not fit in a 64-bit signed integer");
    CHECK_EQ(result.diagnostics.diagnostics()[0].length, std::size_t{19});
}

TEST_CASE("lexer", "negative numbers are a minus operator and a literal") {
    CHECK_EQ(streamOf("-5"), "OP(-) INT(5) EOF");
    CHECK_EQ(streamOf("x-1"), "IDENT(x) OP(-) INT(1) EOF");
}

TEST_CASE("lexer", "digits followed by letters split by longest match") {
    CHECK_EQ(streamOf("12abc"), "INT(12) IDENT(abc) EOF");
    CHECK_EQ(streamOf("abc12"), "IDENT(abc12) EOF");
}

TEST_CASE("lexer", "plain character literals") {
    auto result = lexText("'a' 'Z' ' ' '9' '\"'");
    CHECK_EQ(result.stream(), "CHAR('a') CHAR('Z') CHAR(' ') CHAR('9') CHAR('\"') EOF");
    CHECK_EQ(result.token(0).decodedText, "a");
    CHECK_EQ(result.token(2).decodedText, " ");
    CHECK_EQ(result.token(4).decodedText, "\"");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "character escape sequences") {
    auto result = lexText(R"('\n' '\0' '\\' '\'' '\t' '\a')");
    REQUIRE_EQ(result.tokens.size(), std::size_t{7});
    CHECK_EQ(result.token(0).decodedText, "\n");
    CHECK_EQ(result.token(1).decodedText, std::string(1, '\0'));
    CHECK_EQ(result.token(2).decodedText, "\\");
    CHECK_EQ(result.token(3).decodedText, "'");
    CHECK_EQ(result.token(4).decodedText, "t");
    CHECK_EQ(result.token(5).decodedText, "a");
    CHECK_EQ(result.token(3).lexeme, R"('\'')");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "empty character literal") {
    auto result = lexText("'' x");
    CHECK(result.token(0).is(TokenKind::CharLiteral));
    CHECK(result.token(0).malformed);
    CHECK(result.token(1).is(TokenKind::Identifier));
    CHECK_EQ(result.messages(), std::vector<std::string>{"empty character literal"});
}

TEST_CASE("lexer", "character literal with several characters") {
    auto result = lexText("'ab' ;");
    CHECK(result.token(0).is(TokenKind::CharLiteral));
    CHECK_EQ(result.token(0).lexeme, "'ab'");
    CHECK(result.token(0).malformed);
    CHECK(result.token(1).is(TokenKind::Semicolon));
    CHECK_EQ(result.messages(), std::vector<std::string>{"character literal must contain exactly one character"});
}

TEST_CASE("lexer", "unterminated character literal") {
    auto atEnd = lexText("'a");
    CHECK(atEnd.token(0).malformed);
    CHECK_EQ(atEnd.messages(), std::vector<std::string>{"unterminated character literal"});

    auto atNewline = lexText("x = 'a\ny");
    CHECK_EQ(atNewline.stream(), "IDENT(x) ASSIGN CHAR('a) IDENT(y) EOF");
    CHECK_EQ(atNewline.token(3).location.lineColumn(), "2:1");
    CHECK_EQ(atNewline.messages(), std::vector<std::string>{"unterminated character literal"});

    auto bareQuote = lexText("'");
    CHECK(bareQuote.token(0).malformed);
    CHECK(bareQuote.token(1).is(TokenKind::EndOfFile));

    auto backslashAtEnd = lexText("'\\\nz");
    CHECK(backslashAtEnd.token(0).malformed);
    CHECK(backslashAtEnd.token(1).is(TokenKind::Identifier));
    CHECK_EQ(backslashAtEnd.messages(), std::vector<std::string>{"unterminated character literal"});
}

TEST_CASE("lexer", "character literal must be ASCII") {
    auto result = lexText("'\xC3\xA9' x");
    CHECK(result.token(0).is(TokenKind::CharLiteral));
    CHECK(result.token(0).malformed);
    CHECK_EQ(result.token(1).location.lineColumn(), "1:5");
    CHECK_EQ(result.messages(), std::vector<std::string>{"character literal must hold a single ASCII character"});
}

TEST_CASE("lexer", "plain string literals") {
    auto result = lexText(R"("hello" "" "with space")");
    CHECK_EQ(result.stream(), R"(STRING("hello") STRING("") STRING("with space") EOF)");
    CHECK_EQ(result.token(0).decodedText, "hello");
    CHECK_EQ(result.token(1).decodedText, "");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "string escape sequences") {
    auto result = lexText(R"("a\nb" "say \"hi\"" "back\\slash" "nul\0" "\q")");
    REQUIRE_EQ(result.tokens.size(), std::size_t{6});
    CHECK_EQ(result.token(0).decodedText, "a\nb");
    CHECK_EQ(result.token(1).decodedText, "say \"hi\"");
    CHECK_EQ(result.token(2).decodedText, "back\\slash");
    CHECK_EQ(result.token(3).decodedText, std::string("nul") + '\0');
    CHECK_EQ(result.token(4).decodedText, "q");
    CHECK_EQ(result.token(1).lexeme, R"("say \"hi\"")");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "string may contain comment markers and non ASCII text") {
    auto result = lexText("\"// not /* a comment\" \"caf\xC3\xA9\" x");
    CHECK(result.token(0).is(TokenKind::StringLiteral));
    CHECK_EQ(result.token(0).decodedText, "// not /* a comment");
    CHECK_EQ(result.token(1).decodedText, "caf\xC3\xA9");
    CHECK_EQ(result.token(2).location.lineColumn(), "1:30");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "string length limit") {
    auto ok = lexText("\"" + std::string(256, 's') + "\"");
    CHECK_FALSE(ok.diagnostics.hasErrors());

    auto escaped = lexText("\"" + std::string(255, 's') + "\\n\"");
    CHECK_FALSE(escaped.diagnostics.hasErrors());

    auto tooLong = lexText("\"" + std::string(257, 's') + "\"");
    CHECK(tooLong.token(0).malformed);
    REQUIRE_EQ(tooLong.diagnostics.count(), std::size_t{1});
    CHECK_CONTAINS(tooLong.messages()[0], "longer than the maximum of 256");
}

TEST_CASE("lexer", "unterminated string stops at the end of the line") {
    auto result = lexText("s = \"abc;\nt = 1;");
    CHECK_EQ(result.stream(), "IDENT(s) ASSIGN STRING(\"abc;) IDENT(t) ASSIGN INT(1) SEMI EOF");
    CHECK(result.token(2).is(TokenKind::StringLiteral));
    CHECK(result.token(2).malformed);
    CHECK_EQ(result.token(3).location.lineColumn(), "2:1");
    CHECK_EQ(result.messages(), std::vector<std::string>{"unterminated string literal"});
    CHECK_EQ(result.diagnostics.diagnostics()[0].location.lineColumn(), "1:5");
}

TEST_CASE("lexer", "unterminated string at end of file and before CRLF") {
    auto atEnd = lexText("\"abc");
    CHECK(atEnd.token(0).malformed);
    CHECK_EQ(atEnd.token(0).lexeme, "\"abc");

    auto crlf = lexText("\"abc\r\nx");
    CHECK_EQ(crlf.token(0).lexeme, "\"abc");
    CHECK_EQ(crlf.token(1).location.lineColumn(), "2:1");
    CHECK_EQ(crlf.diagnostics.count(), std::size_t{1});
}

TEST_CASE("lexer", "backslash before the end of the line leaves the string open") {
    auto result = lexText("\"abc\\\nx");
    CHECK(result.token(0).malformed);
    CHECK(result.token(1).is(TokenKind::Identifier));
    CHECK_EQ(result.messages(), std::vector<std::string>{"unterminated string literal"});
}

TEST_CASE("lexer", "every operator") {
    CHECK_EQ(streamOf("+ - * / % ^ ++ -- ! < <= > >= == != && || ="),
             "OP(+) OP(-) OP(*) OP(/) OP(%) OP(^) OP(++) OP(--) OP(!) OP(<) OP(<=) OP(>) OP(>=) OP(==) OP(!=) "
             "OP(&&) OP(||) ASSIGN EOF");
}

TEST_CASE("lexer", "every delimiter") {
    CHECK_EQ(streamOf("( ) [ ] { } , ; :"), "LPAREN RPAREN LBRACKET RBRACKET LBRACE RBRACE COMMA SEMI COLON EOF");
}

TEST_CASE("lexer", "longest match on operators") {
    CHECK_EQ(streamOf("a+++b"), "IDENT(a) OP(++) OP(+) IDENT(b) EOF");
    CHECK_EQ(streamOf("a----b"), "IDENT(a) OP(--) OP(--) IDENT(b) EOF");
    CHECK_EQ(streamOf("x<=y"), "IDENT(x) OP(<=) IDENT(y) EOF");
    CHECK_EQ(streamOf("x=<y"), "IDENT(x) ASSIGN OP(<) IDENT(y) EOF");
    CHECK_EQ(streamOf("<=="), "OP(<=) ASSIGN EOF");
    CHECK_EQ(streamOf("==="), "OP(==) ASSIGN EOF");
    CHECK_EQ(streamOf("!=="), "OP(!=) ASSIGN EOF");
    CHECK_EQ(streamOf("!!x"), "OP(!) OP(!) IDENT(x) EOF");
    CHECK_EQ(streamOf("&&&&"), "OP(&&) OP(&&) EOF");
    CHECK_EQ(streamOf("a>=-b"), "IDENT(a) OP(>=) OP(-) IDENT(b) EOF");
}

TEST_CASE("lexer", "tokens need no whitespace between them") {
    CHECK_EQ(streamOf("x:integer=5;"), "IDENT(x) COLON KW(integer) ASSIGN INT(5) SEMI EOF");
    CHECK_EQ(streamOf("a[i]=f(x,y);"),
             "IDENT(a) LBRACKET IDENT(i) RBRACKET ASSIGN IDENT(f) LPAREN IDENT(x) COMMA IDENT(y) RPAREN SEMI EOF");
}

TEST_CASE("lexer", "line comments") {
    CHECK_EQ(streamOf("x // hi there\ny"), "IDENT(x) COMMENT(// hi there) IDENT(y) EOF");
    CHECK_EQ(streamOf("// only a comment"), "COMMENT(// only a comment) EOF");
    CHECK_EQ(streamOf("//\n"), "COMMENT(//) EOF");
    auto crlf = lexText("// note\r\nx");
    CHECK_EQ(crlf.token(0).lexeme, "// note");
    CHECK_EQ(crlf.token(1).location.lineColumn(), "2:1");
}

TEST_CASE("lexer", "block comments") {
    auto result = lexText("a /* one\ntwo */ b");
    CHECK_EQ(result.stream(), "IDENT(a) COMMENT(/* one\\ntwo */) IDENT(b) EOF");
    CHECK_EQ(result.token(1).location.lineColumn(), "1:3");
    CHECK_EQ(result.token(2).location.lineColumn(), "2:8");
    CHECK_FALSE(result.diagnostics.hasErrors());
    CHECK_EQ(streamOf("/**/x"), "COMMENT(/**/) IDENT(x) EOF");
    CHECK_EQ(streamOf("/***/"), "COMMENT(/***/) EOF");
    CHECK_EQ(streamOf("/* // */ y"), "COMMENT(/* // */) IDENT(y) EOF");
}

TEST_CASE("lexer", "block comments do not nest") {
    CHECK_EQ(streamOf("/* /* */ */"), "COMMENT(/* /* */) OP(*) OP(/) EOF");
}

TEST_CASE("lexer", "unterminated block comment runs to the end of file") {
    auto result = lexText("x = 1;\n/* never closed\ny = 2;");
    CHECK_EQ(result.stream(), "IDENT(x) ASSIGN INT(1) SEMI COMMENT(/* never closed\\ny = 2;) EOF");
    CHECK(result.token(4).malformed);
    CHECK_EQ(result.messages(), std::vector<std::string>{"unterminated block comment"});
    CHECK_EQ(result.diagnostics.diagnostics()[0].location.lineColumn(), "2:1");
    CHECK_EQ(result.diagnostics.diagnostics()[0].length, std::size_t{2});

    auto almost = lexText("/* end *");
    CHECK(almost.token(0).malformed);
    CHECK_EQ(almost.diagnostics.count(), std::size_t{1});
}

TEST_CASE("lexer", "slash alone is division") {
    CHECK_EQ(streamOf("a/b"), "IDENT(a) OP(/) IDENT(b) EOF");
    CHECK_EQ(streamOf("a / /b"), "IDENT(a) OP(/) OP(/) IDENT(b) EOF");
}

TEST_CASE("lexer", "spec example for an invalid character") {
    auto result = lexText("x: integer = 5@;\ny: integer = 10;");
    CHECK_EQ(result.stream(),
             "IDENT(x) COLON KW(integer) ASSIGN INT(5) INVALID('@') SEMI IDENT(y) COLON KW(integer) ASSIGN INT(10) "
             "SEMI EOF");
    CHECK_EQ(result.token(5).location.lineColumn(), "1:15");
    CHECK_EQ(result.messages(), std::vector<std::string>{"invalid character '@'"});
    CHECK_EQ(result.diagnostics.count(bminor::DiagnosticKind::LexicalError), std::size_t{1});
}

TEST_CASE("lexer", "each invalid character is reported and scanning continues") {
    auto result = lexText("# $ ? . ~ ` @ \\");
    CHECK_EQ(result.stream(),
             "INVALID('#') INVALID('$') INVALID('?') INVALID('.') INVALID('~') INVALID('`') INVALID('@') "
             "INVALID('\\') EOF");
    CHECK_EQ(result.diagnostics.count(), std::size_t{8});
    for (std::size_t i = 0; i + 1 < result.tokens.size(); ++i) {
        CHECK(result.token(i).malformed);
    }
}

TEST_CASE("lexer", "single ampersand and bar get a hint") {
    auto result = lexText("a & b | c");
    CHECK_EQ(result.stream(), "IDENT(a) INVALID('&') IDENT(b) INVALID('|') IDENT(c) EOF");
    CHECK_EQ(result.messages(), (std::vector<std::string>{"invalid character '&', did you mean '&&'",
                                                          "invalid character '|', did you mean '||'"}));
}

TEST_CASE("lexer", "non ASCII character is one invalid token") {
    auto result = lexText("x \xC3\xA9 y \xE2\x82\xAC z");
    CHECK_EQ(result.tokens.size(), std::size_t{6});
    CHECK(result.token(1).is(TokenKind::Invalid));
    CHECK_EQ(result.token(1).lexeme, "\xC3\xA9");
    CHECK_EQ(result.token(3).lexeme, "\xE2\x82\xAC");
    CHECK_EQ(result.positions(), (std::vector<std::string>{"1:1", "1:3", "1:5", "1:7", "1:9", "1:10"}));
    CHECK_EQ(result.diagnostics.count(), std::size_t{2});
}

TEST_CASE("lexer", "control characters are shown in hex") {
    auto result = lexText(std::string("a\x01" "b"));
    CHECK_EQ(result.messages(), std::vector<std::string>{"invalid character '\\x01'"});
    CHECK_EQ(result.stream(), "IDENT(a) INVALID('\x01') IDENT(b) EOF");
}

TEST_CASE("lexer", "broken UTF-8 bytes are shown in hex") {
    auto result = lexText("\xFF x \xC3 y \xE2\x82 z");
    CHECK_EQ(result.messages(), (std::vector<std::string>{"invalid character '\\xFF'", "invalid character '\\xC3'",
                                                          "invalid character '\\xE2\\x82'"}));
    CHECK_EQ(result.token(1).lexeme, "x");
    CHECK_EQ(result.token(5).lexeme, "z");
}

TEST_CASE("lexer", "several errors in one file are all reported") {
    auto result = lexText("a @ \"open\nb # 'xy'\n/* tail");
    CHECK_EQ(result.messages(),
             (std::vector<std::string>{"invalid character '@'", "unterminated string literal",
                                       "invalid character '#'", "character literal must contain exactly one character",
                                       "unterminated block comment"}));
    CHECK(result.tokens.back().is(TokenKind::EndOfFile));
}

TEST_CASE("lexer", "spec example for factorial") {
    auto result = lexText("factorial: function integer ( n: integer ) = {\n"
                          "    if (n <= 1) return 1;\n"
                          "    return n * factorial(n - 1);\n"
                          "}\n");
    CHECK_EQ(result.stream(),
             "IDENT(factorial) COLON KW(function) KW(integer) LPAREN IDENT(n) COLON KW(integer) RPAREN ASSIGN LBRACE "
             "KW(if) LPAREN IDENT(n) OP(<=) INT(1) RPAREN KW(return) INT(1) SEMI "
             "KW(return) IDENT(n) OP(*) IDENT(factorial) LPAREN IDENT(n) OP(-) INT(1) RPAREN SEMI "
             "RBRACE EOF");
    CHECK_EQ(result.token(21).location.lineColumn(), "3:12");
    CHECK_EQ(result.token(23).location.lineColumn(), "3:16");
    CHECK_EQ(result.token(23).lexeme, "factorial");
    CHECK_EQ(result.tokens.back().location.lineColumn(), "5:1");
}

TEST_CASE("lexer", "locations with tabs and CRLF line endings") {
    auto result = lexText("\tx\r\n\t\ty = 1;\r\nz");
    CHECK_EQ(result.positions(), (std::vector<std::string>{"1:2", "2:3", "2:5", "2:7", "2:8", "3:1", "3:2"}));
}

TEST_CASE("lexer", "UTF-8 text inside comments does not shift columns") {
    auto result = lexText("/* \xC3\xA9\xC3\xA9 */ x");
    CHECK_EQ(result.token(1).location.lineColumn(), "1:10");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("lexer", "offsets cover the source exactly") {
    std::string text = "f: function void (a: array [] integer) = {\n"
                       "  // loop\n"
                       "  for (i = 0; i < 10; i++) { print a[i], \"\\n\", 'c'; }\n"
                       "  /* done */ return; @ \"open\n"
                       "}";
    auto result = lexText(text);
    std::string rebuilt;
    std::size_t previousEnd = 0;
    for (const bminor::Token& token : result.tokens) {
        REQUIRE(token.location.offset >= previousEnd);
        std::string gap = text.substr(previousEnd, token.location.offset - previousEnd);
        for (char c : gap) {
            CHECK(bminor::isWhitespace(c));
        }
        CHECK_EQ(text.substr(token.location.offset, token.length()), token.lexeme);
        rebuilt += gap + token.lexeme;
        previousEnd = token.endOffset();
    }
    CHECK_EQ(rebuilt, text);
    CHECK_EQ(result.tokens.back().location.offset, text.size());
}

TEST_CASE("lexer", "tokens carry the file name") {
    auto result = lexText("x");
    CHECK_EQ(result.token(0).location.toString(), "test.bminor:1:1");
}

TEST_CASE("lexer", "character classes") {
    CHECK(bminor::isIdentifierStart('_'));
    CHECK(bminor::isIdentifierStart('q'));
    CHECK_FALSE(bminor::isIdentifierStart('5'));
    CHECK(bminor::isIdentifierPart('5'));
    CHECK_FALSE(bminor::isIdentifierPart('-'));
    CHECK(bminor::isWhitespace('\r'));
    CHECK_FALSE(bminor::isWhitespace('\v'));
}
