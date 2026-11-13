#include "common/Diagnostics.hpp"
#include "framework/TestFramework.hpp"
#include "support/LexHelpers.hpp"

#include <sstream>

using bminor::DiagnosticKind;
using bminor::DiagnosticPrinter;

namespace {

std::string printed(const bmtest::LexResult& result) {
    std::ostringstream out;
    DiagnosticPrinter(*result.source).printAll(out, result.diagnostics);
    return out.str();
}

}

TEST_CASE("diagnostics", "headline format") {
    auto result = bmtest::lexText("x: integer = 5@;");
    REQUIRE_EQ(result.diagnostics.count(), std::size_t{1});
    DiagnosticPrinter printer(*result.source);
    CHECK_EQ(printer.headline(result.diagnostics.diagnostics()[0]),
             "test.bminor:1:15: lexical error: invalid character '@'");
}

TEST_CASE("diagnostics", "source line and caret") {
    auto result = bmtest::lexText("x: integer = 5@;");
    CHECK_EQ(printed(result), "test.bminor:1:15: lexical error: invalid character '@'\n"
                              " 1 | x: integer = 5@;\n"
                              "   |               ^\n");
}

TEST_CASE("diagnostics", "underline covers the token length") {
    auto result = bmtest::lexText("s = \"abc;");
    CHECK_EQ(printed(result), "test.bminor:1:5: lexical error: unterminated string literal\n"
                              " 1 | s = \"abc;\n"
                              "   |     ^~~~~\n");
}

TEST_CASE("diagnostics", "caret keeps tabs aligned") {
    auto result = bmtest::lexText("\t\tx @");
    CHECK_EQ(printed(result), "test.bminor:1:5: lexical error: invalid character '@'\n"
                              " 1 | \t\tx @\n"
                              "   | \t\t  ^\n");
}

TEST_CASE("diagnostics", "caret counts UTF-8 characters once") {
    auto result = bmtest::lexText("/* \xC3\xA9 */ #");
    CHECK_EQ(printed(result), "test.bminor:1:9: lexical error: invalid character '#'\n"
                              " 1 | /* \xC3\xA9 */ #\n"
                              "   |         ^\n");
}

TEST_CASE("diagnostics", "underline is clipped to the line") {
    auto result = bmtest::lexText("x = 1;\n/* open\nmore");
    CHECK_EQ(printed(result), "test.bminor:2:1: lexical error: unterminated block comment\n"
                              " 2 | /* open\n"
                              "   | ^~\n");
}

TEST_CASE("diagnostics", "printing without the source line") {
    auto result = bmtest::lexText("@");
    std::ostringstream out;
    DiagnosticPrinter(*result.source, false).printAll(out, result.diagnostics);
    CHECK_EQ(out.str(), "test.bminor:1:1: lexical error: invalid character '@'\n");
}

TEST_CASE("diagnostics", "wide line numbers widen the gutter") {
    std::string text(11, '\n');
    text += "  $";
    auto result = bmtest::lexText(text);
    CHECK_EQ(printed(result), "test.bminor:12:3: lexical error: invalid character '$'\n"
                              " 12 |   $\n"
                              "    |   ^\n");
}

TEST_CASE("diagnostics", "sorting and counting by kind") {
    bminor::DiagnosticEngine engine;
    bminor::SourceLocation late;
    late.offset = 20;
    bminor::SourceLocation early;
    early.offset = 3;
    engine.report(DiagnosticKind::SyntaxError, late, 1, "second");
    engine.report(DiagnosticKind::LexicalError, early, 1, "first");
    engine.report(DiagnosticKind::SyntaxError, early, 1, "third");
    CHECK_EQ(engine.count(), std::size_t{3});
    CHECK_EQ(engine.count(DiagnosticKind::SyntaxError), std::size_t{2});
    CHECK_EQ(engine.count(DiagnosticKind::LexicalError), std::size_t{1});
    CHECK(engine.hasErrors());
    auto sorted = engine.sortedByPosition();
    CHECK_EQ(sorted[0].message, "first");
    CHECK_EQ(sorted[1].message, "third");
    CHECK_EQ(sorted[2].message, "second");
    CHECK_EQ(bminor::diagnosticKindLabel(DiagnosticKind::SyntaxError), "syntax error");
}
