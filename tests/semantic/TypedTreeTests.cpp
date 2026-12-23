#include "ast/AstPrinter.hpp"
#include "framework/TestFramework.hpp"
#include "semantic/Analyzer.hpp"
#include "support/ParseHelpers.hpp"

using namespace bminor;

namespace {

std::string typedTree(const std::string& text) {
    auto parsed = bmtest::parseText(text);
    analyzeProgram(*parsed.program, parsed.diagnostics);
    return astToString(*parsed.program, true);
}

}

TEST_CASE("typed tree", "the factorial example of the spec") {
    CHECK_EQ(typedTree("factorial: function integer ( n: integer ) = {\n"
                       "    if (n <= 1) return 1;\n"
                       "    return n * factorial(n - 1);\n"
                       "}\n"),
             "Program(loc=1:1)\n"
             "  declarations[0]: FuncDecl(name='factorial', loc=1:1, type=(integer) -> integer)\n"
             "    returnType: PrimitiveType(name='integer', loc=1:21)\n"
             "    params[0]: Param(name='n', loc=1:31, type=integer)\n"
             "      declaredType: PrimitiveType(name='integer', loc=1:34)\n"
             "    body: Block(loc=1:46)\n"
             "      statements[0]: IfStmt(loc=2:5)\n"
             "        condition: BinaryExpr(op='<=', loc=2:9, type=boolean)\n"
             "          left: Identifier(name='n', loc=2:9, type=integer)\n"
             "          right: IntLiteral(value=1, loc=2:14, type=integer)\n"
             "        then: ReturnStmt(loc=2:17)\n"
             "          value: IntLiteral(value=1, loc=2:24, type=integer)\n"
             "      statements[1]: ReturnStmt(loc=3:5)\n"
             "        value: BinaryExpr(op='*', loc=3:12, type=integer)\n"
             "          left: Identifier(name='n', loc=3:12, type=integer)\n"
             "          right: CallExpr(callee='factorial', loc=3:16, type=integer)\n"
             "            callee: Identifier(name='factorial', loc=3:16, type=(integer) -> integer)\n"
             "            args[0]: BinaryExpr(op='-', loc=3:26, type=integer)\n"
             "              left: Identifier(name='n', loc=3:26, type=integer)\n"
             "              right: IntLiteral(value=1, loc=3:30, type=integer)\n");
}

TEST_CASE("typed tree", "nested arrays keep the type of every level") {
    std::string tree = typedTree("grid: array [2] array [3] boolean = {{true}, {false}};\n"
                                 "f: function boolean () = { return grid[1][2]; }\n");
    CHECK_CONTAINS(tree, "initializer: InitializerList(loc=1:37, type=array [2] array [3] boolean)");
    CHECK_CONTAINS(tree, "elements[0]: InitializerList(loc=1:38, type=array [3] boolean)");
    CHECK_CONTAINS(tree, "value: IndexExpr(loc=2:35, type=boolean)");
    CHECK_CONTAINS(tree, "array: IndexExpr(loc=2:35, type=array [3] boolean)");
    CHECK_CONTAINS(tree, "array: Identifier(name='grid', loc=2:35, type=array [2] array [3] boolean)");
}

TEST_CASE("typed tree", "a wrong expression is shown with the error type") {
    std::string tree = typedTree("f: function integer (n: integer) = { return n + \"x\"; }\n");
    CHECK_CONTAINS(tree, "value: BinaryExpr(op='+', loc=1:45, type=<error>)");
    CHECK_CONTAINS(tree, "left: Identifier(name='n', loc=1:45, type=integer)");
    CHECK_CONTAINS(tree, "right: StringLiteral(value=\"x\", loc=1:49, type=string)");
}

TEST_CASE("typed tree", "a call to a name that is not declared has the error type") {
    std::string tree = typedTree("f: function void () = { lost(1); }\n");
    CHECK_CONTAINS(tree, "expression: CallExpr(callee='lost', loc=1:25, type=<error>)");
    CHECK_CONTAINS(tree, "callee: Identifier(name='lost', loc=1:25, type=<error>)");
    CHECK_CONTAINS(tree, "args[0]: IntLiteral(value=1, loc=1:30, type=integer)");
}

TEST_CASE("typed tree", "a name has the type of the symbol that it refers to") {
    std::string tree = typedTree("x: integer = 1;\n"
                                 "f: function void () = {\n"
                                 "    print x;\n"
                                 "    x: string = \"inner\";\n"
                                 "    print x;\n"
                                 "}\n");
    CHECK_CONTAINS(tree, "values[0]: Identifier(name='x', loc=3:11, type=integer)");
    CHECK_CONTAINS(tree, "values[0]: Identifier(name='x', loc=5:11, type=string)");
}

TEST_CASE("typed tree", "the plain tree stays the same after the analysis") {
    const std::string text = "f: function integer (n: integer) = { return f(n); }\n";
    auto parsed = bmtest::parseText(text);
    std::string before = parsed.ast();
    analyzeProgram(*parsed.program, parsed.diagnostics);
    CHECK_EQ(parsed.ast(), before);
}
