#include "framework/TestFramework.hpp"
#include "intellisense/Completion.hpp"
#include "semantic/Analyzer.hpp"
#include "support/ParseHelpers.hpp"

using namespace bminor;

namespace {

CompletionResult complete(std::string text) {
    std::size_t cursor = text.find('|');
    text.erase(cursor, 1);
    auto parsed = bmtest::parseText(text);
    auto table = analyzeProgram(*parsed.program, parsed.diagnostics);
    return completeAt(parsed.tokens, *table, cursor);
}

std::string labels(const std::string& text) {
    std::string result;
    for (const CompletionItem& item : complete(text).items) {
        result += (result.empty() ? "" : " ") + item.label + (item.matchesExpected ? "*" : "");
    }
    return result;
}

const std::string globals = "count: integer = 1;\n"
                            "flag: boolean = true;\n"
                            "names: array [2] string = {\"a\", \"b\"};\n"
                            "show: function void (text: string, times: integer) = { print text, times; }\n"
                            "size: function integer (values: array [] string) = { return 2; }\n";

std::string inMain(const std::string& body) {
    return globals + "main: function integer () = {\n" + body;
}

}

TEST_CASE("completion", "the example of the spec") {
    auto result = complete("sum: function integer (a: integer, b: integer) = {\n"
                           "   result: integer = a + b;\n"
                           "   res|\n"
                           "}\n");
    REQUIRE_EQ(result.items.size(), std::size_t{1});
    CHECK_EQ(result.items[0].label, "result");
    CHECK_EQ(result.items[0].kind, "Variable");
    CHECK_EQ(result.items[0].detail, "integer");
}

TEST_CASE("completion", "a statement offers every visible symbol from the inner scope outwards") {
    CHECK_EQ(labels(inMain("total: integer = 0;\n{ step: char; | }\n}\n")),
             "step total count flag names show size main");
}

TEST_CASE("completion", "names that are out of scope are never offered") {
    CHECK_EQ(labels(inMain("{ inner: integer; }\ninn|\n}\n")), "");
    CHECK_EQ(labels(inMain("l|\nlater: integer;\n}\n") + "last: integer = 1;\n"), "flag");
    CHECK_EQ(labels(inMain("t|\n}\n")), "count");
    CHECK_EQ(labels(inMain("te|\n}\n")), "");
}

TEST_CASE("completion", "a function that is defined further down is offered") {
    CHECK_EQ(labels(inMain("hel|\n}\n") + "helper: function void () = { }\n"), "helper");
}

TEST_CASE("completion", "a hidden name appears once with the inner type") {
    auto result = complete(inMain("count: string = \"x\";\ncou|\n}\n"));
    REQUIRE_EQ(result.items.size(), std::size_t{1});
    CHECK_EQ(result.items[0].detail, "string");
}

TEST_CASE("completion", "a variable is not offered inside its own initializer") {
    CHECK_EQ(labels(inMain("fresh: integer = fre|;\n}\n")), "");
    CHECK_EQ(labels(inMain("fresh: integer = 1;\nfre|\n}\n")), "fresh");
}

TEST_CASE("completion", "arguments put the symbols of the parameter type first") {
    CHECK_EQ(labels(inMain("word: string = \"x\";\nshow(|\n}\n")), "word* names count flag size main show");
    CHECK_EQ(labels(inMain("word: string = \"x\";\nshow(word, |);\n}\n")), "count* size* main* word flag names show");
    CHECK_EQ(labels(inMain("print size(|);\n}\n")), "names* count flag size main show");
}

TEST_CASE("completion", "the expected type is also known outside of calls") {
    auto expectedAt = [](const std::string& body) {
        auto result = complete(inMain(body));
        return result.expectedType ? typeName(*result.expectedType) : std::string("nothing");
    };
    CHECK_EQ(expectedAt("return |\n}\n"), "integer");
    CHECK_EQ(expectedAt("flag = |\n}\n"), "boolean");
    CHECK_EQ(expectedAt("names[0] = |\n}\n"), "string");
    CHECK_EQ(expectedAt("names = |\n}\n"), "nothing");
    CHECK_EQ(expectedAt("lost = |\n}\n"), "nothing");
    CHECK_EQ(expectedAt("show(\"a\", 1, |\n}\n"), "nothing");
    CHECK_EQ(expectedAt("lost(|\n}\n"), "nothing");
    CHECK_EQ(expectedAt("if (|\n}\n"), "boolean");
}

TEST_CASE("completion", "types are offered where a type is needed") {
    CHECK_EQ(labels("x: |"), "integer boolean char string array function");
    CHECK_EQ(labels("f: function |"), "integer boolean char string void");
    CHECK_EQ(labels("f: function void (a: |"), "integer boolean char string array");
    CHECK_EQ(labels("x: array [3] |"), "integer boolean char string array");
    CHECK_EQ(labels(inMain("x: bo|\n}\n")), "boolean");
}

TEST_CASE("completion", "loose matching helps only when no name starts with the prefix") {
    CHECK_EQ(labels(inMain("COU|\n}\n")), "count");
    CHECK_EQ(labels(inMain("cnt|\n}\n")), "count");
    CHECK_EQ(labels(inMain("s|\n}\n")), "show size");
    CHECK(matchesLoosely("average", "avg"));
    CHECK_FALSE(matchesLoosely("average", "gva"));
}

TEST_CASE("completion", "unfinished code around the cursor") {
    CHECK_EQ(labels(inMain("total: integer = 1;\nif (flag) {\n    tot|\n")), "total");
    CHECK_EQ(labels(inMain("total: integer = 1;\nfor (total = 0; tot|\n}\n")), "total");
    CHECK_EQ(labels(inMain("total: integer = 1;\nshow(names[0], tot|\nflag = false;\n}\n")), "total*");
    CHECK_EQ(labels(inMain("broken: integer = ;\ntotal: integer = 1;\ntot|\n}\n")), "total");
}

TEST_CASE("completion", "a variable with a broken value is offered only below its declaration") {
    CHECK_EQ(labels(inMain("other: integer = ;\noth|\n}\n")), "other");
    CHECK_EQ(labels(inMain("other: integer = ;|\n}\n")), "other count flag names show size main");
    CHECK_EQ(labels(inMain("other: integer = |\n}\n")), "count* size* main* flag names show");
    CHECK_EQ(labels(inMain("other: integer = |\nprint 1;\n}\n")), "count* size* main* flag names show");
}
