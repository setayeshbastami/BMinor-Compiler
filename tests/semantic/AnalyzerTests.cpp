#include "framework/TestFramework.hpp"
#include "semantic/Analyzer.hpp"
#include "support/ParseHelpers.hpp"

using namespace bminor;

namespace {

std::vector<std::string> codesOf(const std::string& text) {
    auto parsed = bmtest::parseText(text);
    analyzeProgram(*parsed.program, parsed.diagnostics);
    std::vector<std::string> codes;
    for (const Diagnostic& diagnostic : parsed.diagnostics.sortedByPosition()) {
        codes.push_back(diagnostic.code);
    }
    return codes;
}

}

TEST_CASE("analyzer", "name errors and type errors are reported in one run") {
    CHECK_EQ(codesOf("main: function integer () = {\n"
                     "    x: integer = lost;\n"
                     "    x = \"text\";\n"
                     "    print x;\n"
                     "    return true;\n"
                     "}\n"),
             (std::vector<std::string>{"undefined-symbol", "assignment-type-mismatch", "return-type-mismatch"}));
}

TEST_CASE("analyzer", "types are checked in the parts that survive a syntax error") {
    CHECK_EQ(codesOf("main: function integer () = {\n"
                     "    x: integer = ;\n"
                     "    return 'c';\n"
                     "}\n"),
             (std::vector<std::string>{"unexpected-token", "return-type-mismatch"}));
}

TEST_CASE("analyzer", "a literal with a lexical error does not cause a type error") {
    CHECK_EQ(codesOf("a: array [99999999999999999999] integer;\nmain: function integer () = { return a[0]; }\n"),
             std::vector<std::string>{"integer-out-of-range"});
}

TEST_CASE("analyzer", "a correct program has no diagnostics") {
    CHECK_EQ(codesOf("twice: function integer (n: integer) = { return n * 2; }\n"
                     "main: function integer () = { return twice(21); }\n"),
             std::vector<std::string>{});
}
