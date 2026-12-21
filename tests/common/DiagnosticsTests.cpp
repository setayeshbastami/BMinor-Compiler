#include "common/Diagnostics.hpp"
#include "framework/TestFramework.hpp"
#include "support/LexHelpers.hpp"
#include "support/ParseHelpers.hpp"

#include <sstream>

using bminor::DiagnosticKind;
using bminor::DiagnosticPrinter;
using bminor::Phase;
using bminor::Severity;

namespace {

std::string printed(const bmtest::LexResult& result) {
    std::ostringstream out;
    DiagnosticPrinter(*result.source).printAll(out, result.diagnostics);
    return out.str();
}

std::string firstCode(const bminor::DiagnosticEngine& engine) {
    if (engine.count() == 0) {
        return "no diagnostic";
    }
    return engine.sortedByPosition().front().code;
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
    engine.report(DiagnosticKind::SyntaxError, "unexpected-token", late, 1, "second");
    engine.report(DiagnosticKind::LexicalError, "unrecognized-character", early, 1, "first");
    engine.report(DiagnosticKind::SyntaxError, "missing-delimiter", early, 1, "third");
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

TEST_CASE("diagnostics", "every kind has a label and a severity and a phase") {
    CHECK_EQ(bminor::diagnosticKindLabel(DiagnosticKind::LexicalError), "lexical error");
    CHECK_EQ(bminor::diagnosticKindLabel(DiagnosticKind::SemanticError), "semantic error");
    CHECK_EQ(bminor::diagnosticKindLabel(DiagnosticKind::SemanticWarning), "semantic warning");
    CHECK_EQ(bminor::diagnosticKindLabel(DiagnosticKind::SemanticInfo), "semantic info");
    CHECK(bminor::severityOf(DiagnosticKind::LexicalError) == Severity::Error);
    CHECK(bminor::severityOf(DiagnosticKind::SyntaxError) == Severity::Error);
    CHECK(bminor::severityOf(DiagnosticKind::SemanticError) == Severity::Error);
    CHECK(bminor::severityOf(DiagnosticKind::SemanticWarning) == Severity::Warning);
    CHECK(bminor::severityOf(DiagnosticKind::SemanticInfo) == Severity::Info);
    CHECK(bminor::phaseOf(DiagnosticKind::LexicalError) == Phase::Lexical);
    CHECK(bminor::phaseOf(DiagnosticKind::SyntaxError) == Phase::Syntax);
    CHECK(bminor::phaseOf(DiagnosticKind::SemanticWarning) == Phase::Semantic);
    CHECK_EQ(bminor::severityName(Severity::Error), "error");
    CHECK_EQ(bminor::severityName(Severity::Warning), "warning");
    CHECK_EQ(bminor::severityName(Severity::Info), "info");
    CHECK_EQ(bminor::phaseName(Phase::Lexical), "lexical");
    CHECK_EQ(bminor::phaseName(Phase::Syntax), "syntax");
    CHECK_EQ(bminor::phaseName(Phase::Semantic), "semantic");
}

TEST_CASE("diagnostics", "only errors count as errors") {
    bminor::DiagnosticEngine engine;
    bminor::SourceLocation where;
    engine.report(DiagnosticKind::SemanticWarning, "shadowed-symbol", where, 1, "warning");
    engine.report(DiagnosticKind::SemanticInfo, "unused-variable", where, 1, "info");
    CHECK_FALSE(engine.hasErrors());
    CHECK_EQ(engine.count(Severity::Warning), std::size_t{1});
    CHECK_EQ(engine.count(Severity::Info), std::size_t{1});
    CHECK_EQ(engine.count(Severity::Error), std::size_t{0});
    engine.report(DiagnosticKind::SemanticError, "undefined-symbol", where, 1, "error");
    CHECK(engine.hasErrors());
    CHECK_EQ(engine.count(Severity::Error), std::size_t{1});
}

TEST_CASE("diagnostics", "summary line counts each severity") {
    bminor::DiagnosticEngine engine;
    CHECK_EQ(bminor::summaryLine(engine), "summary: 0 errors, 0 warnings, 0 infos");
    bminor::SourceLocation where;
    engine.report(DiagnosticKind::SyntaxError, "unexpected-token", where, 1, "e");
    engine.report(DiagnosticKind::SemanticWarning, "shadowed-symbol", where, 1, "w");
    engine.report(DiagnosticKind::SemanticWarning, "shadowed-symbol", where, 1, "w");
    engine.report(DiagnosticKind::SemanticInfo, "unused-variable", where, 1, "i");
    CHECK_EQ(bminor::summaryLine(engine), "summary: 1 error, 2 warnings, 1 info");
}

TEST_CASE("diagnostics", "warnings and infos use their own label") {
    auto result = bmtest::lexText("x: integer = 5;");
    bminor::DiagnosticEngine engine;
    bminor::SourceLocation where = result.tokens.front().location;
    engine.report(DiagnosticKind::SemanticInfo, "unused-variable", where, 1, "variable 'x' is never used");
    std::ostringstream out;
    DiagnosticPrinter(*result.source).printAll(out, engine);
    CHECK_EQ(out.str(), "test.bminor:1:1: semantic info: variable 'x' is never used\n"
                        " 1 | x: integer = 5;\n"
                        "   | ^\n");
}

TEST_CASE("diagnostics", "lexical errors have stable codes") {
    CHECK_EQ(firstCode(bmtest::lexText("x @").diagnostics), "unrecognized-character");
    CHECK_EQ(firstCode(bmtest::lexText("s = \"abc").diagnostics), "unterminated-string");
    CHECK_EQ(firstCode(bmtest::lexText("c = '';").diagnostics), "empty-char");
    CHECK_EQ(firstCode(bmtest::lexText("/* open").diagnostics), "unterminated-comment");
    CHECK_EQ(firstCode(bmtest::lexText("n = 99999999999999999999;").diagnostics), "integer-out-of-range");
}

TEST_CASE("diagnostics", "syntax errors tell a missing delimiter from an unexpected token") {
    CHECK_EQ(firstCode(bmtest::parseText("x: integer = 5\ny: integer = 3;").diagnostics), "missing-delimiter");
    CHECK_EQ(firstCode(bmtest::parseText("f: function void () = { print (1; }").diagnostics), "missing-delimiter");
    CHECK_EQ(firstCode(bmtest::parseText("a: array [3 integer;").diagnostics), "missing-delimiter");
    CHECK_EQ(firstCode(bmtest::parseText("f: function void () = { print 1;").diagnostics), "missing-delimiter");
    CHECK_EQ(firstCode(bmtest::parseText("x: integer = ;").diagnostics), "unexpected-token");
    CHECK_EQ(firstCode(bmtest::parseText("x: 5;").diagnostics), "unexpected-token");
    CHECK_EQ(firstCode(bmtest::parseText("f: function void () = { 1 = x; }").diagnostics),
             "invalid-assignment-target");
}

TEST_CASE("diagnostics", "every reported diagnostic has a code") {
    auto result = bmtest::parseText("x: integer = 5@\nf: function void () = { while (x) print x; 1++; }");
    REQUIRE(result.diagnostics.count() > std::size_t{1});
    for (const bminor::Diagnostic& diagnostic : result.diagnostics.diagnostics()) {
        CHECK_FALSE(diagnostic.code.empty());
    }
}
