#include "framework/TestFramework.hpp"
#include "semantic/Analyzer.hpp"
#include "semantic/SymbolPrinter.hpp"
#include "support/ParseHelpers.hpp"

#include <sstream>

using namespace bminor;

namespace {

std::string symbolsOf(const std::string& text) {
    auto parsed = bmtest::parseText(text);
    auto table = analyzeProgram(*parsed.program, parsed.diagnostics);
    std::ostringstream out;
    printSymbolTable(out, *table);
    return out.str();
}

}

TEST_CASE("symbol printer", "the factorial example of the spec") {
    CHECK_EQ(symbolsOf("factorial: function integer ( n: integer ) = {\n"
                       "    if (n <= 1) { return 1; }\n"
                       "    return n * factorial(n - 1);\n"
                       "}\n"),
             "Global Scope\n"
             "  [function]  'factorial' : (integer) -> integer  defined at 1:1\n"
             "  Function Scope [factorial]\n"
             "    [param]     'n' : integer  defined at 1:31  initialized, used\n"
             "    -- References resolved in Pass 2 --\n"
             "    use  'n'         at 2:9   -> resolves to [param] defined at 1:31\n"
             "    use  'n'         at 3:12  -> resolves to [param] defined at 1:31\n"
             "    call 'factorial' at 3:16  -> resolves to [function] defined at 1:1\n"
             "    use  'n'         at 3:26  -> resolves to [param] defined at 1:31\n"
             "    Block Scope [if-true branch]\n"
             "      (no new declarations)\n");
}

TEST_CASE("symbol printer", "the two pass example of the spec") {
    CHECK_EQ(symbolsOf("g: integer = 1;\n"
                       "square: function integer (n: integer);\n"
                       "\n"
                       "main: function integer () = {\n"
                       "    x: integer = square(g);\n"
                       "    return sum(x, 3);\n"
                       "}\n"
                       "\n"
                       "sum: function integer (a: integer, b: integer) = {\n"
                       "    return a + b;\n"
                       "}\n"),
             "Global Scope\n"
             "  [var]       'g'      : integer                        defined at 1:1    initialized, used\n"
             "  [function]  'square' : (integer) -> integer           prototype at 2:1\n"
             "  [function]  'main'   : () -> integer                  defined at 4:1\n"
             "  [function]  'sum'    : (integer, integer) -> integer  defined at 9:1\n"
             "  Function Scope [main]\n"
             "    [var]       'x' : integer  defined at 5:5  initialized, used\n"
             "    -- References resolved in Pass 2 --\n"
             "    call 'square' at 5:18  -> resolves to [function] prototype at 2:1\n"
             "    use  'g'      at 5:25  -> resolves to [var] defined at 1:1\n"
             "    call 'sum'    at 6:12  -> resolves to [function] defined at 9:1\n"
             "    use  'x'      at 6:16  -> resolves to [var] defined at 5:5\n"
             "  Function Scope [sum]\n"
             "    [param]     'a' : integer  defined at 9:24  initialized, used\n"
             "    [param]     'b' : integer  defined at 9:36  initialized, used\n"
             "    -- References resolved in Pass 2 --\n"
             "    use  'a' at 10:12  -> resolves to [param] defined at 9:24\n"
             "    use  'b' at 10:16  -> resolves to [param] defined at 9:36\n");
}

TEST_CASE("symbol printer", "a definition also shows its prototype") {
    CHECK_CONTAINS(symbolsOf("f: function void ();\nf: function void () = { }\n"),
                   "  [function]  'f' : () -> void  defined at 2:1  prototype at 1:1\n");
}

TEST_CASE("symbol printer", "the flags of variables") {
    std::string text = symbolsOf("main: function void () = {\n"
                                 "    a: integer;\n"
                                 "    b: integer = 1;\n"
                                 "    print b;\n"
                                 "}\n");
    CHECK_CONTAINS(text, "'a' : integer  defined at 2:5  uninitialized, unused\n");
    CHECK_CONTAINS(text, "'b' : integer  defined at 3:5  initialized, used\n");
}

TEST_CASE("symbol printer", "a use in a branch without braces belongs to the branch") {
    CHECK_CONTAINS(symbolsOf("main: function void (n: integer) = {\n    if (true) print n;\n}\n"),
                   "    Block Scope [if-true branch]\n"
                   "      (no new declarations)\n"
                   "      -- References resolved in Pass 2 --\n"
                   "      use  'n' at 2:21  -> resolves to [param] defined at 1:22\n");
}

TEST_CASE("symbol printer", "names that are not declared are not listed as resolved") {
    std::string text = symbolsOf("main: function void () = { print lost; }\n");
    CHECK(text.find("lost") == std::string::npos);
    CHECK(text.find("References") == std::string::npos);
}

TEST_CASE("symbol printer", "an empty program") {
    CHECK_EQ(symbolsOf(""), "Global Scope\n  (no new declarations)\n");
}
