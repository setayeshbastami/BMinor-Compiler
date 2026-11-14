#include "framework/TestFramework.hpp"
#include "highlight/AnsiRenderer.hpp"
#include "highlight/Highlighter.hpp"
#include "support/ParseHelpers.hpp"

using namespace bminor;

namespace {

struct Highlighted {
    bmtest::ParseResult parsed;
    std::vector<HighlightSpan> spans;
};

Highlighted highlight(std::string text) {
    Highlighted result{bmtest::parseText(std::move(text)), {}};
    result.spans = highlightTokens(result.parsed.tokens, result.parsed.program.get(), result.parsed.diagnostics);
    return result;
}

std::string describe(const Highlighted& result, const HighlightSpan& span) {
    return result.parsed.source->text().substr(span.offset, span.length) + ":" +
           std::string(highlightClassName(span.kind)) + (span.error ? "!" : "");
}

std::vector<std::string> classesOf(std::string text) {
    Highlighted result = highlight(std::move(text));
    std::vector<std::string> out;
    for (const HighlightSpan& span : result.spans) {
        out.push_back(describe(result, span));
    }
    return out;
}

std::vector<std::string> identifierRoles(std::string text) {
    Highlighted result = highlight(std::move(text));
    std::vector<std::string> out;
    std::size_t index = 0;
    for (const Token& token : result.parsed.tokens) {
        if (token.is(TokenKind::EndOfFile)) {
            continue;
        }
        if (token.is(TokenKind::Identifier)) {
            out.push_back(describe(result, result.spans.at(index)));
        }
        ++index;
    }
    return out;
}

std::string stripAnsi(const std::string& text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\x1b' && i + 1 < text.size() && text[i + 1] == '[') {
            std::size_t end = text.find('m', i);
            if (end == std::string::npos) {
                break;
            }
            i = end;
            continue;
        }
        out += text[i];
    }
    return out;
}

std::string ansiOf(std::string text) {
    Highlighted result = highlight(text);
    return renderAnsi(result.parsed.source->text(), result.spans);
}

}

TEST_CASE("highlight", "spec example for factorial") {
    CHECK_EQ(classesOf("factorial: function integer ( n: integer ) = {\n"
                       "    if (n <= 1) return 1;\n"
                       "    return n * factorial(n - 1);\n"
                       "}\n"),
             (std::vector<std::string>{
                 "factorial:fn", "::punc", "function:kw", "integer:type", "(:punc", "n:var", "::punc",
                 "integer:type", "):punc", "=:op", "{:punc", "if:kw", "(:punc", "n:var", "<=:op", "1:int",
                 "):punc", "return:kw", "1:int", ";:punc", "return:kw", "n:var", "*:op", "factorial:fn",
                 "(:punc", "n:var", "-:op", "1:int", "):punc", ";:punc", "}:punc"}));
}

TEST_CASE("highlight", "names are resolved through scopes") {
    CHECK_EQ(identifierRoles("count: integer = 0;\n"
                             "step: function void () = { count = count + 1; }\n"
                             "main: function void () = {\n"
                             "  step();\n"
                             "  later(count);\n"
                             "  x: integer = step;\n"
                             "  y: integer = later;\n"
                             "  { step: integer = 1; step = step + 2; }\n"
                             "  step();\n"
                             "}\n"
                             "later: function void (v: integer) = { print v; }\n"),
             (std::vector<std::string>{"count:var", "step:fn", "count:var", "count:var", "main:fn", "step:fn",
                                       "later:fn", "count:var", "x:var", "step:fn", "y:var", "later:fn",
                                       "step:var", "step:var", "step:var", "step:fn", "later:fn", "v:var",
                                       "v:var"}));
}

TEST_CASE("highlight", "parameters and locals shadow functions") {
    CHECK_EQ(identifierRoles("f: function void ();\n"
                             "g: function void (f: integer) = { print f; }\n"
                             "h: function void () = { f(); }\n"),
             (std::vector<std::string>{"f:fn", "g:fn", "f:var", "f:var", "h:fn", "f:fn"}));
}

TEST_CASE("highlight", "local prototypes are functions") {
    CHECK_EQ(identifierRoles("main: function void () = {\n"
                             "  helper: function integer (n: integer);\n"
                             "  x: integer = helper;\n"
                             "}\n"),
             (std::vector<std::string>{"main:fn", "helper:fn", "n:var", "x:var", "helper:fn"}));
}

TEST_CASE("highlight", "array is a type inside a type") {
    CHECK_EQ(classesOf("a: array [3] integer;"),
             (std::vector<std::string>{"a:var", "::punc", "array:type", "[:punc", "3:int", "]:punc", "integer:type",
                                       ";:punc"}));
}

TEST_CASE("highlight", "literals and comments") {
    CHECK_EQ(classesOf("// note\ns: string = \"hi\"; /* c */ c: char = 'x'; b: boolean = false;"),
             (std::vector<std::string>{"// note:cmt", "s:var", "::punc", "string:type", "=:op", "\"hi\":str",
                                       ";:punc", "/* c */:cmt", "c:var", "::punc", "char:type", "=:op",
                                       "'x':chr", ";:punc", "b:var", "::punc", "boolean:type", "=:op",
                                       "false:bool", ";:punc"}));
}

TEST_CASE("highlight", "lexical errors are marked with their message") {
    auto result = highlight("x: integer = 5@;");
    REQUIRE_EQ(result.spans.size(), std::size_t{7});
    CHECK_EQ(describe(result, result.spans[5]), "@:bad!");
    CHECK_EQ(result.spans[5].messages, std::vector<std::string>{"lexical error: invalid character '@'"});
    CHECK_FALSE(result.spans[4].error);
}

TEST_CASE("highlight", "malformed literals keep their class and are marked") {
    auto result = highlight("s: string = \"open;\nt: integer;");
    CHECK_EQ(describe(result, result.spans[4]), "\"open;:str!");
    CHECK_EQ(result.spans[4].messages, std::vector<std::string>{"lexical error: unterminated string literal"});
}

TEST_CASE("highlight", "syntax errors are marked on the token where they were found") {
    auto result = highlight("x: integer = ;\ny: integer;");
    CHECK_EQ(describe(result, result.spans[4]), ";:punc!");
    CHECK_EQ(result.spans[4].messages,
             std::vector<std::string>{"syntax error: expected an expression but found ';'"});
    CHECK_EQ(describe(result, result.spans[5]), "y:var");
}

TEST_CASE("highlight", "names in skipped code fall back to variables") {
    auto result = highlight("x: integer = ;\nfoo bar;");
    CHECK_EQ(describe(result, result.spans[5]), "foo:var");
    CHECK_EQ(describe(result, result.spans[6]), "bar:var");
}

TEST_CASE("highlight", "highlighting works without a tree") {
    auto parsed = bmtest::parseText("f: function void () = { g(); }");
    auto spans = highlightTokens(parsed.tokens, nullptr, parsed.diagnostics);
    REQUIRE_EQ(spans.size(), std::size_t{13});
    CHECK(spans[0].kind == HighlightClass::Variable);
}

TEST_CASE("ansi", "exact escape codes for a declaration") {
    CHECK_EQ(ansiOf("x: integer = 5;"),
             "x: \x1b[36minteger\x1b[0m \x1b[38;5;250m=\x1b[0m \x1b[38;5;208m5\x1b[0m;");
}

TEST_CASE("ansi", "keywords and function names") {
    std::string out = ansiOf("f: function void () = { return true; }");
    CHECK_CONTAINS(out, "\x1b[33mf\x1b[0m");
    CHECK_CONTAINS(out, "\x1b[34;1mfunction\x1b[0m");
    CHECK_CONTAINS(out, "\x1b[34;1mreturn\x1b[0m");
    CHECK_CONTAINS(out, "\x1b[38;5;208mtrue\x1b[0m");
}

TEST_CASE("ansi", "strings and comments") {
    CHECK_CONTAINS(ansiOf("s: string = \"a\";"), "\x1b[38;5;113m\"a\"\x1b[0m");
    CHECK_CONTAINS(ansiOf("c: char = 'a';"), "\x1b[38;5;113m'a'\x1b[0m");
    CHECK_EQ(ansiOf("// x"), "\x1b[2;3;38;5;245m// x\x1b[0m");
}

TEST_CASE("ansi", "styles are closed before every line break") {
    CHECK_EQ(ansiOf("/* a\nb */"), "\x1b[2;3;38;5;245m/* a\x1b[0m\n\x1b[2;3;38;5;245mb */\x1b[0m");
    CHECK_EQ(ansiOf("/*\n\n*/"), "\x1b[2;3;38;5;245m/*\x1b[0m\n\n\x1b[2;3;38;5;245m*/\x1b[0m");
}

TEST_CASE("ansi", "errors are red and underlined") {
    CHECK_EQ(ansiOf("@"), "\x1b[4;31m@\x1b[0m");
    CHECK_CONTAINS(ansiOf("x: integer = ;"), "\x1b[4;31m;\x1b[0m");
    CHECK_CONTAINS(ansiOf("s: string = \"open"), "\x1b[4;31m\"open\x1b[0m");
}

TEST_CASE("ansi", "removing the escape codes gives back the source") {
    const std::string samples[] = {
        "factorial: function integer ( n: integer ) = {\n    if (n <= 1) return 1;\n    return n * factorial(n - 1);\n}\n",
        "x: integer = 5@;\r\ny: integer = 10;\r\n",
        "\t/* multi\n line \xC3\xA9 */ s: string = \"caf\xC3\xA9\\n\";\n// tail",
        "a: array [2] boolean = {true, false};\nf: function void () = {\n  while (x) { print 'q', \"open\n}\n/* unclosed",
        "",
        "   \n\n",
    };
    for (const std::string& sample : samples) {
        CHECK_EQ(stripAnsi(ansiOf(sample)), sample);
    }
}

TEST_CASE("ansi", "every class has a style that matches the spec table") {
    CHECK_EQ(ansiStyle(HighlightClass::Keyword, false), "34;1");
    CHECK_EQ(ansiStyle(HighlightClass::TypeName, false), "36");
    CHECK_EQ(ansiStyle(HighlightClass::Variable, false), "");
    CHECK_EQ(ansiStyle(HighlightClass::FunctionName, false), "33");
    CHECK_EQ(ansiStyle(HighlightClass::Integer, false), "38;5;208");
    CHECK_EQ(ansiStyle(HighlightClass::Boolean, false), "38;5;208");
    CHECK_EQ(ansiStyle(HighlightClass::String, false), "38;5;113");
    CHECK_EQ(ansiStyle(HighlightClass::Operator, false), "38;5;250");
    CHECK_EQ(ansiStyle(HighlightClass::Comment, false), "2;3;38;5;245");
    CHECK_EQ(ansiStyle(HighlightClass::Integer, true), "4;31");
}
