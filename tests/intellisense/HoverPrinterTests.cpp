#include "framework/TestFramework.hpp"
#include "intellisense/HoverPrinter.hpp"
#include "semantic/Analyzer.hpp"
#include "support/ParseHelpers.hpp"

#include <sstream>

using namespace bminor;

namespace {

const std::string source = "add: function integer (a: integer, b: integer);\n"
                           "add: function integer (a: integer, b: integer) = {\n"
                           "    return a + lost;\n"
                           "}\n"
                           "later: function void ();\n";

struct Output {
    std::string text;
    std::string json;
};

Output hoverOver(int line, int column) {
    auto parsed = bmtest::parseText(source);
    auto table = analyzeProgram(*parsed.program, parsed.diagnostics);
    SourceLocation cursor;
    cursor.file = parsed.source->sharedName();
    cursor.line = line;
    cursor.column = column;
    cursor.offset = parsed.source->offsetAt(line, column).value_or(0);
    HoverResult result = hoverAt(parsed.tokens, *parsed.program, *table, cursor.offset);
    std::ostringstream out;
    printHover(out, cursor, result);
    return {out.str(), hoverJson(cursor, result)};
}

}

TEST_CASE("hover printer", "a parameter") {
    std::string text = hoverOver(3, 12).text;
    CHECK_CONTAINS(text, ":3:12\n\nname: a\nkind: parameter\ntype: integer\nscope: Function Scope [add]\n");
    CHECK_CONTAINS(text, "declared at: ");
    CHECK_CONTAINS(text, ":2:24\n");
    CHECK(text.find("signature") == std::string::npos);
}

TEST_CASE("hover printer", "a function has its signature and both places") {
    std::string text = hoverOver(1, 1).text;
    CHECK_CONTAINS(text, "type: (integer, integer) -> integer\n");
    CHECK_CONTAINS(text, "signature: add: function integer (a: integer, b: integer)\n");
    CHECK_CONTAINS(text, ":2:1\nprototype at: ");
    CHECK_CONTAINS(text, ":1:1\n");
}

TEST_CASE("hover printer", "a function without a body has only the place of its prototype") {
    std::string text = hoverOver(5, 1).text;
    CHECK(text.find("declared at") == std::string::npos);
    CHECK_CONTAINS(text, "prototype at: ");
}

TEST_CASE("hover printer", "nothing to show") {
    CHECK_CONTAINS(hoverOver(3, 5).text, "\n\nno name at this position\n");
    CHECK_CONTAINS(hoverOver(3, 17).text, "\n\n'lost' has no symbol here\n");
}

TEST_CASE("hover printer", "the same result as JSON") {
    std::string json = hoverOver(3, 12).json;
    CHECK_CONTAINS(json, "\"line\": 3");
    CHECK_CONTAINS(json, "\"kind\": \"parameter\"");
    CHECK_CONTAINS(json, "\"definition_loc\"");
    CHECK_CONTAINS(hoverOver(1, 1).json, "\"signature\": {");
    CHECK_CONTAINS(hoverOver(3, 17).json, "\"name\": \"lost\"");
    CHECK_CONTAINS(hoverOver(3, 17).json, "\"symbol\": null");
    CHECK_CONTAINS(hoverOver(3, 5).json, "\"name\": null");
}
