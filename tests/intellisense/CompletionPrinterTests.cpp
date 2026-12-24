#include "framework/TestFramework.hpp"
#include "intellisense/CompletionPrinter.hpp"

#include <sstream>

using namespace bminor;

namespace {

SourceLocation cursorAt(int line, int column) {
    SourceLocation cursor;
    cursor.file = std::make_shared<const std::string>("prog.bminor");
    cursor.line = line;
    cursor.column = column;
    return cursor;
}

CompletionResult argumentResult() {
    CompletionResult result;
    result.context.kind = ContextKind::Argument;
    result.context.expected.source = Expectation::Source::Argument;
    result.context.expected.name = "add";
    result.context.expected.number = 1;
    result.context.prefix = "co";
    result.expectedType = integerType();
    result.items = {{"count", "Variable", "integer", true}, {"compare", "Function", "(char) -> boolean", false}};
    return result;
}

}

TEST_CASE("completion printer", "a table with the columns of the spec") {
    std::ostringstream out;
    printCompletion(out, cursorAt(4, 9), argumentResult());
    CHECK_EQ(out.str(), "cursor: prog.bminor:4:9\n"
                        "context: argument 2 of 'add'\n"
                        "prefix: 'co'\n"
                        "expected type: integer\n"
                        "\n"
                        "Label    Kind      Detail\n"
                        "count    Variable  integer\n"
                        "compare  Function  (char) -> boolean\n");
}

TEST_CASE("completion printer", "an empty result says so") {
    std::ostringstream out;
    printCompletion(out, cursorAt(1, 1), CompletionResult{});
    CHECK_EQ(out.str(), "cursor: prog.bminor:1:1\ncontext: none\nprefix: ''\n\nno suggestions\n");
}

TEST_CASE("completion printer", "the same result as JSON") {
    std::string json = completionJson(cursorAt(4, 9), argumentResult());
    CHECK_CONTAINS(json, "\"line\": 4");
    CHECK_CONTAINS(json, "\"context\": \"argument 2 of 'add'\"");
    CHECK_CONTAINS(json, "\"expected_type\": \"integer\"");
    CHECK_CONTAINS(json, "\"label\": \"compare\"");
    CHECK_CONTAINS(json, "\"matches_expected_type\": false");
    CHECK_CONTAINS(completionJson(cursorAt(1, 1), CompletionResult{}), "\"expected_type\": null");
}
