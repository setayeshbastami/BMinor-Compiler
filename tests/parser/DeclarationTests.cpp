#include "framework/TestFramework.hpp"
#include "support/ParseHelpers.hpp"

using bmtest::errorsOf;
using bmtest::parseText;

TEST_CASE("declarations", "program location is its first token") {
    auto result = parseText("// note\n\n  x: integer;");
    CHECK_CONTAINS(result.ast(), "Program(loc=3:3, type=null)");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("declarations", "empty program") {
    auto result = parseText("");
    CHECK_EQ(result.ast(), "Program(loc=1:1, type=null)\n");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("declarations", "global variables with and without initializer") {
    auto result = parseText("x: integer;\ny: boolean = true;\n");
    CHECK_EQ(result.ast(), "Program(loc=1:1, type=null)\n"
                           "  declarations[0]: VarDecl(name='x', loc=1:1, type=null)\n"
                           "    declaredType: PrimitiveType(name='integer', loc=1:4, type=null)\n"
                           "  declarations[1]: VarDecl(name='y', loc=2:1, type=null)\n"
                           "    declaredType: PrimitiveType(name='boolean', loc=2:4, type=null)\n"
                           "    initializer: BooleanLiteral(value=true, loc=2:14, type=null)\n");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("declarations", "every primitive type") {
    auto result = parseText("a: integer; b: boolean; c: char = 'q'; d: string = \"s\"; e: void;");
    CHECK_EQ(result.program->declarations.size(), std::size_t{5});
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("declarations", "array with initializer list") {
    auto result = parseText("a: array [3] integer = {1, 2, 3};");
    CHECK_EQ(result.ast(), "Program(loc=1:1, type=null)\n"
                           "  declarations[0]: VarDecl(name='a', loc=1:1, type=null)\n"
                           "    declaredType: ArrayType(loc=1:4, type=null)\n"
                           "      size: IntLiteral(value=3, loc=1:11, type=null)\n"
                           "      elementType: PrimitiveType(name='integer', loc=1:14, type=null)\n"
                           "    initializer: InitializerList(loc=1:24, type=null)\n"
                           "      elements[0]: IntLiteral(value=1, loc=1:25, type=null)\n"
                           "      elements[1]: IntLiteral(value=2, loc=1:28, type=null)\n"
                           "      elements[2]: IntLiteral(value=3, loc=1:31, type=null)\n");
}

TEST_CASE("declarations", "nested arrays and nested initializers") {
    auto result = parseText("m: array [2] array [2] boolean = {{true, false}, {false, true}};");
    CHECK_FALSE(result.diagnostics.hasErrors());
    auto* variable = dynamic_cast<bminor::VarDecl*>(result.program->declarations.at(0).get());
    REQUIRE(variable != nullptr);
    CHECK_EQ(bminor::typeToString(*variable->declaredType), "array [2] array [2] boolean");
    REQUIRE(variable->initializer != nullptr);
    CHECK_EQ(bmtest::bracketed(*variable->initializer), "{{true, false}, {false, true}}");
}

TEST_CASE("declarations", "array size can be any expression") {
    auto result = parseText("a: array [n + 1] char;");
    CHECK_FALSE(result.diagnostics.hasErrors());
    CHECK_CONTAINS(result.ast(), "size: BinaryExpr(op='+', loc=1:11, type=null)");
}

TEST_CASE("declarations", "function definition with parameters and body") {
    auto result = parseText("sum: function integer (a: array [] integer, n: integer) = {\n"
                            "  total: integer = 0;\n"
                            "  total = total + n;\n"
                            "}");
    CHECK_FALSE(result.diagnostics.hasErrors());
    CHECK_EQ(result.ast(), "Program(loc=1:1, type=null)\n"
                           "  declarations[0]: FuncDecl(name='sum', loc=1:1, type=null)\n"
                           "    returnType: PrimitiveType(name='integer', loc=1:15, type=null)\n"
                           "    params[0]: Param(name='a', loc=1:24, type=null)\n"
                           "      declaredType: ArrayType(loc=1:27, type=null)\n"
                           "        elementType: PrimitiveType(name='integer', loc=1:36, type=null)\n"
                           "    params[1]: Param(name='n', loc=1:45, type=null)\n"
                           "      declaredType: PrimitiveType(name='integer', loc=1:48, type=null)\n"
                           "    body: Block(loc=1:59, type=null)\n"
                           "      statements[0]: DeclStmt(loc=2:3, type=null)\n"
                           "        declaration: VarDecl(name='total', loc=2:3, type=null)\n"
                           "          declaredType: PrimitiveType(name='integer', loc=2:10, type=null)\n"
                           "          initializer: IntLiteral(value=0, loc=2:20, type=null)\n"
                           "      statements[1]: ExprStmt(loc=3:3, type=null)\n"
                           "        expression: AssignExpr(loc=3:3, type=null)\n"
                           "          target: Identifier(name='total', loc=3:3, type=null)\n"
                           "          value: BinaryExpr(op='+', loc=3:11, type=null)\n"
                           "            left: Identifier(name='total', loc=3:11, type=null)\n"
                           "            right: Identifier(name='n', loc=3:19, type=null)\n");
}

TEST_CASE("declarations", "function prototypes") {
    auto result = parseText("show: function void (s: string);\nnow: function integer ();");
    CHECK_FALSE(result.diagnostics.hasErrors());
    CHECK_CONTAINS(result.ast(), "FuncDecl(name='show', prototype, loc=1:1, type=null)");
    CHECK_CONTAINS(result.ast(), "FuncDecl(name='now', prototype, loc=2:1, type=null)");
}

TEST_CASE("declarations", "local prototypes and nested blocks are allowed") {
    auto result = parseText("main: function void () = {\n"
                            "  helper: function integer (x: integer);\n"
                            "  { inner: char; { } }\n"
                            "  helper(3);\n"
                            "}");
    CHECK_FALSE(result.diagnostics.hasErrors());
}

TEST_CASE("declarations", "comments and lexical errors do not disturb the parser") {
    auto commented = parseText("/* header */ x: integer; // tail\n");
    CHECK_FALSE(commented.diagnostics.hasErrors());
    CHECK_EQ(commented.program->declarations.size(), std::size_t{1});

    auto lexical = parseText("x: integer = 5@;\ny: integer = 10;");
    CHECK_EQ(lexical.syntaxErrorCount(), std::size_t{0});
    CHECK_EQ(lexical.diagnostics.count(bminor::DiagnosticKind::LexicalError), std::size_t{1});
    CHECK_EQ(lexical.program->declarations.size(), std::size_t{2});
}

TEST_CASE("declarations", "missing semicolon") {
    CHECK_EQ(errorsOf("x: integer = 5\ny: integer = 6;"),
             std::vector<std::string>{"2:1 expected ';' after the variable declaration but found identifier 'y'"});
}

TEST_CASE("declarations", "missing colon") {
    CHECK_EQ(errorsOf("x integer;"),
             std::vector<std::string>{"1:3 expected ':' after the name in a declaration but found keyword 'integer'"});
}

TEST_CASE("declarations", "unknown type name") {
    CHECK_EQ(errorsOf("x: foo;"), std::vector<std::string>{"1:4 expected a type but found identifier 'foo'"});
    CHECK_EQ(errorsOf("x: array integer;"),
             std::vector<std::string>{"1:10 expected '[' after 'array' but found keyword 'integer'"});
    CHECK_EQ(errorsOf("x: array [3;"),
             std::vector<std::string>{"1:12 expected ']' to close the array size but found ';'"});
}

TEST_CASE("declarations", "bad parameter lists") {
    CHECK_EQ(errorsOf("f: function integer (a integer) = {}"),
             std::vector<std::string>{"1:24 expected ':' after the parameter name but found keyword 'integer'"});
    CHECK_EQ(errorsOf("f: function integer (a: integer,) = {}"),
             std::vector<std::string>{"1:33 expected a name for the parameter but found ')'"});
    CHECK_EQ(errorsOf("f: function integer a: integer) = {}"),
             std::vector<std::string>{"1:21 expected '(' after the return type but found identifier 'a'"});
}

TEST_CASE("declarations", "statement at the top level") {
    CHECK_EQ(errorsOf("print x;"), std::vector<std::string>{"1:1 expected a declaration but found keyword 'print'"});
    CHECK_EQ(errorsOf("x = 1;"),
             std::vector<std::string>{"1:3 expected ':' after the name in a declaration but found '='"});
}

TEST_CASE("declarations", "unclosed block at end of file") {
    CHECK_EQ(errorsOf("f: function void () = {\n  x = 1;\n"),
             std::vector<std::string>{"3:1 expected '}' to close the block that starts at 1:23 but found end of file"});
}

TEST_CASE("declarations", "nested function definition") {
    auto result = parseText("f: function void () = {\n  g: function void () = { }\n}");
    CHECK_EQ(result.errors(), std::vector<std::string>{"2:23 function definitions cannot be nested inside a block"});
    CHECK_EQ(result.program->declarations.size(), std::size_t{1});
}

TEST_CASE("declarations", "function body without equals sign") {
    auto result = parseText("main: function void () {\n}");
    CHECK_EQ(result.errors(), std::vector<std::string>{"1:24 expected '=' before the body of function 'main'"});
    auto* function = dynamic_cast<bminor::FuncDecl*>(result.program->declarations.at(0).get());
    REQUIRE(function != nullptr);
    CHECK_FALSE(function->isPrototype());
}

TEST_CASE("declarations", "prototype without semicolon") {
    CHECK_EQ(errorsOf("f: function void ()\ng: integer;"),
             std::vector<std::string>{"2:1 expected '=' or ';' after the function header but found identifier 'g'"});
}

TEST_CASE("declarations", "empty initializer") {
    CHECK_EQ(errorsOf("x: integer = ;"), std::vector<std::string>{"1:14 expected an expression but found ';'"});
    CHECK_EQ(errorsOf("a: array [2] integer = {};"),
             std::vector<std::string>{"1:25 expected an expression but found '}'"});
}

TEST_CASE("declarations", "syntax error tokens are recorded for highlighting") {
    auto result = parseText("x: integer = ;");
    CHECK_EQ(result.errorOffsets, std::vector<std::size_t>{13});
    auto clean = parseText("x: integer;");
    CHECK(clean.errorOffsets.empty());
}

TEST_CASE("declarations", "syntax errors use the syntax error kind") {
    auto result = parseText("x: ;");
    CHECK_EQ(result.syntaxErrorCount(), std::size_t{1});
    CHECK_EQ(result.diagnostics.count(bminor::DiagnosticKind::LexicalError), std::size_t{0});
}

TEST_CASE("declarations", "a function remembers that its parameter list was broken") {
    auto broken = bmtest::parseText("f: function void (a: integer b: integer) = { }\n");
    CHECK(dynamic_cast<bminor::FuncDecl&>(*broken.program->declarations.at(0)).hasBrokenHeader);
    auto correct = bmtest::parseText("f: function void (a: integer, b: integer) = { }\n");
    CHECK_FALSE(dynamic_cast<bminor::FuncDecl&>(*correct.program->declarations.at(0)).hasBrokenHeader);
}
