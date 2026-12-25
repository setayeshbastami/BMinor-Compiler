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

TEST_CASE("analyzer", "a broken declaration gives one message and its name stays known") {
    for (const char* text :
         {"main: function integer () = {\n    x: integer = ;\n    x = 1;\n    return x;\n}\n",
          "main: function integer () = {\n    x: array [3 integer;\n    x[0] = 1;\n    return x[0];\n}\n",
          "x: integer = ;\nmain: function integer () = { return x + 1; }\n",
          "main: function integer () = {\n    n: integer = 1;\n    x: boolean = n & 1;\n    if (x) { return n; }\n"
          "    return 0;\n}\n",
          "x: foo;\nmain: function integer () = { return x; }\n",
          "f: function integer (a: , b: integer) = { return a + b; }\nmain: function integer () = { return f(1); }\n",
          "f: function foo (a: integer) = { return a; }\nmain: function integer () = { return f(1); }\n",
          "f: function integer (a: integer);\nf: function integer (a: ) = { return a; }\n",
          "f: function integer (a: );\nf: function integer (a: integer) = { return a; }\n"}) {
        auto result = bmtest::parseText(text);
        analyzeProgram(*result.program, result.diagnostics);
        CHECK_EQ(result.diagnostics.count(), std::size_t{1});
    }
}

TEST_CASE("analyzer", "a variable with a broken value still has its type") {
    CHECK_EQ(codesOf("main: function integer () = {\n    x: integer = ;\n    x = \"a\";\n    return x;\n}\n"),
             (std::vector<std::string>{"unexpected-token", "assignment-type-mismatch"}));
}
