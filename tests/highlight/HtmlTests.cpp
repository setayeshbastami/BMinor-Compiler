#include "framework/TestFramework.hpp"
#include "highlight/Highlighter.hpp"
#include "highlight/HtmlRenderer.hpp"
#include "support/ParseHelpers.hpp"
#include "support/TextHelpers.hpp"

using namespace bminor;
using bmtest::isValidUtf8;
using bmtest::stripTagsAndUnescape;

namespace {

struct Rendered {
    bmtest::ParseResult parsed;
    std::string code;
    std::string page;
};

Rendered render(std::string text) {
    Rendered result{bmtest::parseText(std::move(text)), {}, {}};
    auto spans = highlightTokens(result.parsed.tokens, result.parsed.program.get(), result.parsed.diagnostics);
    result.code = renderHtmlCode(result.parsed.source->text(), spans);
    result.page = renderHtmlPage(*result.parsed.source, spans, result.parsed.diagnostics);
    return result;
}

std::size_t countOf(const std::string& text, const std::string& part) {
    std::size_t count = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1)) {
        ++count;
    }
    return count;
}

}

TEST_CASE("html", "spans for a declaration") {
    CHECK_EQ(render("x: integer = 5;").code,
             "<span class=\"var\">x</span><span class=\"punc\">:</span> <span class=\"type\">integer</span> "
             "<span class=\"op\">=</span> <span class=\"lit int\">5</span><span class=\"punc\">;</span>");
}

TEST_CASE("html", "spans for the spec example") {
    std::string code = render("factorial: function integer ( n: integer ) = {\n"
                              "    if (n <= 1) return 1;\n"
                              "    return n * factorial(n - 1);\n"
                              "}\n")
                           .code;
    CHECK_CONTAINS(code, "<span class=\"fn\">factorial</span><span class=\"punc\">:</span> "
                         "<span class=\"kw\">function</span> <span class=\"type\">integer</span>");
    CHECK_CONTAINS(code, "<span class=\"kw\">if</span> <span class=\"punc\">(</span><span class=\"var\">n</span> "
                         "<span class=\"op\">&lt;=</span> <span class=\"lit int\">1</span>");
    CHECK_CONTAINS(code, "<span class=\"op\">*</span> <span class=\"fn\">factorial</span><span class=\"punc\">(</span>");
    CHECK_EQ(countOf(code, "<span class=\"fn\">factorial</span>"), std::size_t{2});
}

TEST_CASE("html", "literal and comment classes") {
    std::string code = render("// hi\ns: string = \"a\"; c: char = 'b'; t: boolean = true;").code;
    CHECK_CONTAINS(code, "<span class=\"cmt\">// hi</span>");
    CHECK_CONTAINS(code, "<span class=\"lit str\">&quot;a&quot;</span>");
    CHECK_CONTAINS(code, "<span class=\"lit chr\">&#39;b&#39;</span>");
    CHECK_CONTAINS(code, "<span class=\"lit bool\">true</span>");
}

TEST_CASE("html", "special characters are escaped") {
    std::string code = render("b: boolean = a < c && d > e;\ns: string = \"<b>&amp;</b>\";").code;
    CHECK_CONTAINS(code, "<span class=\"op\">&lt;</span>");
    CHECK_CONTAINS(code, "<span class=\"op\">&amp;&amp;</span>");
    CHECK_CONTAINS(code, "<span class=\"op\">&gt;</span>");
    CHECK_CONTAINS(code, "&quot;&lt;b&gt;&amp;amp;&lt;/b&gt;&quot;");
    CHECK(code.find("<b>") == std::string::npos);
}

TEST_CASE("html", "errors are marked and carry their message") {
    std::string code = render("x: integer = 5@;").code;
    CHECK_CONTAINS(code, "<span class=\"err\" title=\"lexical error: invalid character &#39;@&#39;\">@</span>");

    std::string syntax = render("x: integer = ;").code;
    CHECK_CONTAINS(syntax, "<span class=\"punc err\" title=\"syntax error: expected an expression but found "
                           "&#39;;&#39;\">;</span>");

    std::string literal = render("s: string = \"open").code;
    CHECK_CONTAINS(literal, "<span class=\"lit str err\" title=\"lexical error: unterminated string literal\">");
}

TEST_CASE("html", "page is standalone and has no script") {
    std::string page = render("x: integer;").page;
    CHECK(page.rfind("<!DOCTYPE html>\n", 0) == 0);
    CHECK_CONTAINS(page, "<meta charset=\"utf-8\">");
    CHECK_CONTAINS(page, "<title>test.bminor - B-Minor</title>");
    CHECK_CONTAINS(page, "<style>");
    CHECK_CONTAINS(page, ".kw {");
    CHECK_CONTAINS(page, "<pre class=\"code\"><code>");
    CHECK_CONTAINS(page, "<div class=\"summary\">no errors</div>");
    CHECK(page.find("<script") == std::string::npos);
    CHECK(page.find("<link") == std::string::npos);
    CHECK(page.find("http") == std::string::npos);
    CHECK(page.find("<section class=\"diagnostics\">") == std::string::npos);
    CHECK_EQ(page.substr(page.size() - 8), "</html>\n");
}

TEST_CASE("html", "error list links to the lines") {
    std::string page = render("x: integer = 5@;\ny: integer = ;\n").page;
    CHECK_CONTAINS(page, "<div class=\"summary bad\">1 lexical error and 1 syntax error</div>");
    CHECK_CONTAINS(page, "<li><a href=\"#L1\">1:15</a> lexical error: invalid character &#39;@&#39;</li>");
    CHECK_CONTAINS(page, "<li><a href=\"#L2\">2:14</a> syntax error: expected an expression but found &#39;;&#39;</li>");
    CHECK_CONTAINS(page, "<span id=\"L2\">2</span>");
}

TEST_CASE("html", "summary wording") {
    CHECK_CONTAINS(render("x: integer = ;\ny: integer = ;").page, "2 syntax errors</div>");
    CHECK_CONTAINS(render("@ #").page, "2 lexical errors</div>");
}

TEST_CASE("html", "summary counts semantic errors and warnings") {
    auto source = SourceFile::fromString("test.bminor", "x: integer;\n");
    DiagnosticEngine diagnostics;
    SourceLocation where{source->sharedName(), 1, 1, 0};
    diagnostics.report(DiagnosticKind::SemanticError, "duplicate-declaration", where, 1, "first");
    diagnostics.report(DiagnosticKind::SemanticWarning, "shadowed-symbol", where, 1, "second");
    std::string page = renderHtmlPage(*source, {}, diagnostics);
    CHECK_CONTAINS(page, "1 semantic error and 1 warning</div>");
    CHECK_CONTAINS(page, "<h2>Errors</h2>");

    DiagnosticEngine warningsOnly;
    warningsOnly.report(DiagnosticKind::SemanticWarning, "shadowed-symbol", where, 1, "only");
    warningsOnly.report(DiagnosticKind::SemanticInfo, "unused-variable", where, 1, "note");
    std::string quiet = renderHtmlPage(*source, {}, warningsOnly);
    CHECK_CONTAINS(quiet, "<div class=\"summary\">1 warning and 1 info</div>");
    CHECK_CONTAINS(quiet, "<h2>Warnings</h2>");
    CHECK_CONTAINS(quiet, "semantic warning: only");
}

TEST_CASE("html", "warnings get a tooltip but are not marked as errors") {
    auto parsed = bmtest::parseText("x: integer;\n");
    DiagnosticEngine diagnostics;
    diagnostics.report(DiagnosticKind::SemanticWarning, "shadowed-symbol", parsed.tokens[0].location, 1, "hidden");
    auto spans = highlightTokens(parsed.tokens, parsed.program.get(), diagnostics);
    REQUIRE(!spans.empty());
    CHECK_FALSE(spans[0].error);
    REQUIRE_EQ(spans[0].messages.size(), std::size_t{1});
    CHECK_EQ(spans[0].messages[0], "semantic warning: hidden");

    diagnostics.report(DiagnosticKind::SemanticError, "duplicate-declaration", parsed.tokens[0].location, 1, "again");
    CHECK(highlightTokens(parsed.tokens, parsed.program.get(), diagnostics)[0].error);
}

TEST_CASE("html", "line numbers match the visible lines") {
    CHECK_EQ(countOf(render("a: integer;\nb: integer;\n").page, "<span id=\"L"), std::size_t{2});
    CHECK_EQ(countOf(render("a: integer;\nb: integer;").page, "<span id=\"L"), std::size_t{2});
    CHECK_EQ(countOf(render("a: integer;\n\n\n").page, "<span id=\"L"), std::size_t{3});
    CHECK_EQ(countOf(render("").page, "<span id=\"L"), std::size_t{1});
}

TEST_CASE("html", "the code keeps the exact source text") {
    const std::string samples[] = {
        "factorial: function integer ( n: integer ) = {\n    if (n <= 1) return 1;\n}\n",
        "\n\nx: integer = 5@;\r\ny: string = \"<&>\";\r\n",
        "\t/* multi\n line \xC3\xA9 */ s: string = \"caf\xC3\xA9 \\\"q\\\"\";\n// tail '",
        "f: function void () = {\n  while (x) { print 'q', \"open\n}\n/* unclosed",
    };
    for (const std::string& sample : samples) {
        CHECK_EQ(stripTagsAndUnescape(render(sample).code), sample);
    }
}

TEST_CASE("html", "invalid UTF-8 and control bytes are replaced") {
    std::string code = render(std::string("x: integer; \xFF\xC3 \x01 /* \xE2\x82 */")).code;
    CHECK(isValidUtf8(code));
    CHECK_EQ(countOf(code, "&#xFFFD;"), std::size_t{5});
    CHECK_CONTAINS(code, "title=\"lexical error: invalid character &#39;\\xFF&#39;\"");
    CHECK_EQ(escapeHtml("\xF0\x9F\x98\x80"), "\xF0\x9F\x98\x80");
    CHECK_EQ(escapeHtml("\xED\xA0\x80"), "&#xFFFD;&#xFFFD;&#xFFFD;");
    CHECK_EQ(escapeHtml("\xC0\xAF"), "&#xFFFD;&#xFFFD;");
}

TEST_CASE("html", "class names for every kind") {
    CHECK_EQ(htmlClassFor(HighlightClass::Keyword, false), "kw");
    CHECK_EQ(htmlClassFor(HighlightClass::TypeName, false), "type");
    CHECK_EQ(htmlClassFor(HighlightClass::FunctionName, false), "fn");
    CHECK_EQ(htmlClassFor(HighlightClass::Variable, true), "var err");
    CHECK_EQ(htmlClassFor(HighlightClass::Integer, false), "lit int");
    CHECK_EQ(htmlClassFor(HighlightClass::Invalid, true), "err");
    CHECK_EQ(htmlClassFor(HighlightClass::Comment, false), "cmt");
}
