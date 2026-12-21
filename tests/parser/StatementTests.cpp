#include "framework/TestFramework.hpp"
#include "support/ParseHelpers.hpp"

#include <stdexcept>

using bmtest::errorsOf;
using bmtest::parseText;

namespace {

std::string inFunction(const std::string& body) {
    return "f: function void () = {\n" + body + "\n}";
}

bminor::BlockStmt& bodyOf(const bmtest::ParseResult& result) {
    auto* function = dynamic_cast<bminor::FuncDecl*>(result.program->declarations.at(0).get());
    if (function == nullptr || function->body == nullptr) {
        throw std::runtime_error("no function body");
    }
    return *function->body;
}

}

TEST_CASE("statements", "spec example for factorial") {
    auto result = parseText("factorial: function integer ( n: integer ) = {\n"
                            "    if (n <= 1) return 1;\n"
                            "    return n * factorial(n - 1);\n"
                            "}\n");
    CHECK_FALSE(result.diagnostics.hasErrors());
    CHECK_EQ(result.ast(), "Program(loc=1:1, type=null)\n"
                           "  declarations[0]: FuncDecl(name='factorial', loc=1:1, type=null)\n"
                           "    returnType: PrimitiveType(name='integer', loc=1:21, type=null)\n"
                           "    params[0]: Param(name='n', loc=1:31, type=null)\n"
                           "      declaredType: PrimitiveType(name='integer', loc=1:34, type=null)\n"
                           "    body: Block(loc=1:46, type=null)\n"
                           "      statements[0]: IfStmt(loc=2:5, type=null)\n"
                           "        condition: BinaryExpr(op='<=', loc=2:9, type=null)\n"
                           "          left: Identifier(name='n', loc=2:9, type=null)\n"
                           "          right: IntLiteral(value=1, loc=2:14, type=null)\n"
                           "        then: ReturnStmt(loc=2:17, type=null)\n"
                           "          value: IntLiteral(value=1, loc=2:24, type=null)\n"
                           "      statements[1]: ReturnStmt(loc=3:5, type=null)\n"
                           "        value: BinaryExpr(op='*', loc=3:12, type=null)\n"
                           "          left: Identifier(name='n', loc=3:12, type=null)\n"
                           "          right: CallExpr(callee='factorial', loc=3:16, type=null)\n"
                           "            args[0]: BinaryExpr(op='-', loc=3:26, type=null)\n"
                           "              left: Identifier(name='n', loc=3:26, type=null)\n"
                           "              right: IntLiteral(value=1, loc=3:30, type=null)\n");
}

TEST_CASE("statements", "if with and without else") {
    auto result = parseText(inFunction("if (a) x = 1; else { x = 2; }\nif (b) print b;"));
    CHECK_FALSE(result.diagnostics.hasErrors());
    auto& body = bodyOf(result);
    REQUIRE_EQ(body.statements.size(), std::size_t{2});
    auto* first = dynamic_cast<bminor::IfStmt*>(body.statements[0].get());
    auto* second = dynamic_cast<bminor::IfStmt*>(body.statements[1].get());
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    CHECK(dynamic_cast<bminor::ExprStmt*>(first->thenBranch.get()) != nullptr);
    CHECK(dynamic_cast<bminor::BlockStmt*>(first->elseBranch.get()) != nullptr);
    CHECK(second->elseBranch == nullptr);
}

TEST_CASE("statements", "dangling else belongs to the nearest if") {
    auto result = parseText(inFunction("if (a) if (b) x = 1; else x = 2;"));
    CHECK_FALSE(result.diagnostics.hasErrors());
    auto& body = bodyOf(result);
    REQUIRE_EQ(body.statements.size(), std::size_t{1});
    auto* outer = dynamic_cast<bminor::IfStmt*>(body.statements[0].get());
    REQUIRE(outer != nullptr);
    CHECK(outer->elseBranch == nullptr);
    auto* inner = dynamic_cast<bminor::IfStmt*>(outer->thenBranch.get());
    REQUIRE(inner != nullptr);
    CHECK(inner->elseBranch != nullptr);
}

TEST_CASE("statements", "braces move the else to the outer if") {
    auto result = parseText(inFunction("if (a) { if (b) x = 1; } else x = 2;"));
    auto* outer = dynamic_cast<bminor::IfStmt*>(bodyOf(result).statements.at(0).get());
    REQUIRE(outer != nullptr);
    CHECK(outer->elseBranch != nullptr);
}

TEST_CASE("statements", "else if chains") {
    auto result = parseText(inFunction("if (a) x = 1; else if (b) x = 2; else x = 3;"));
    CHECK_FALSE(result.diagnostics.hasErrors());
    auto* first = dynamic_cast<bminor::IfStmt*>(bodyOf(result).statements.at(0).get());
    REQUIRE(first != nullptr);
    auto* second = dynamic_cast<bminor::IfStmt*>(first->elseBranch.get());
    REQUIRE(second != nullptr);
    CHECK(second->elseBranch != nullptr);
}

TEST_CASE("statements", "for loop with every part") {
    auto result = parseText(inFunction("for (i = 0; i < 10; i++) print i;"));
    CHECK_FALSE(result.diagnostics.hasErrors());
    auto* loop = dynamic_cast<bminor::ForStmt*>(bodyOf(result).statements.at(0).get());
    REQUIRE(loop != nullptr);
    CHECK_EQ(bmtest::bracketed(*loop->init), "(i = 0)");
    CHECK_EQ(bmtest::bracketed(*loop->condition), "(i < 10)");
    CHECK_EQ(bmtest::bracketed(*loop->step), "(i++)");
    CHECK(dynamic_cast<bminor::PrintStmt*>(loop->body.get()) != nullptr);
}

TEST_CASE("statements", "for loop parts are optional") {
    auto empty = parseText(inFunction("for (;;) { }"));
    CHECK_FALSE(empty.diagnostics.hasErrors());
    auto* loop = dynamic_cast<bminor::ForStmt*>(bodyOf(empty).statements.at(0).get());
    REQUIRE(loop != nullptr);
    CHECK(loop->init == nullptr);
    CHECK(loop->condition == nullptr);
    CHECK(loop->step == nullptr);

    auto middle = parseText(inFunction("for (; i < n;) i++;"));
    CHECK_FALSE(middle.diagnostics.hasErrors());
    auto* other = dynamic_cast<bminor::ForStmt*>(bodyOf(middle).statements.at(0).get());
    REQUIRE(other != nullptr);
    CHECK(other->init == nullptr);
    CHECK(other->condition != nullptr);
    CHECK(other->step == nullptr);
}

TEST_CASE("statements", "print lists") {
    auto result = parseText(inFunction("print;\nprint a, \"x\", 'c', f(1) + 2;"));
    CHECK_FALSE(result.diagnostics.hasErrors());
    auto& body = bodyOf(result);
    auto* none = dynamic_cast<bminor::PrintStmt*>(body.statements.at(0).get());
    auto* many = dynamic_cast<bminor::PrintStmt*>(body.statements.at(1).get());
    REQUIRE(none != nullptr);
    REQUIRE(many != nullptr);
    CHECK(none->values.empty());
    REQUIRE_EQ(many->values.size(), std::size_t{4});
    CHECK_EQ(bmtest::bracketed(*many->values[3]), "(f(1) + 2)");
}

TEST_CASE("statements", "return with and without value") {
    auto result = parseText(inFunction("return;\nreturn a[0] + 1;"));
    CHECK_FALSE(result.diagnostics.hasErrors());
    auto& body = bodyOf(result);
    auto* bare = dynamic_cast<bminor::ReturnStmt*>(body.statements.at(0).get());
    auto* valued = dynamic_cast<bminor::ReturnStmt*>(body.statements.at(1).get());
    REQUIRE(bare != nullptr);
    REQUIRE(valued != nullptr);
    CHECK(bare->value == nullptr);
    CHECK_EQ(bmtest::bracketed(*valued->value), "(a[0] + 1)");
}

TEST_CASE("statements", "statement locations are the first token") {
    auto result = parseText(inFunction("  for (;;) {}\n  print 1;\n  { }\n  x: integer;\n  x = 2;"));
    auto& body = bodyOf(result);
    std::vector<std::string> locations;
    for (const auto& statement : body.statements) {
        locations.push_back(statement->location.lineColumn());
    }
    CHECK_EQ(locations, (std::vector<std::string>{"2:3", "3:3", "4:3", "5:3", "6:3"}));
}

TEST_CASE("statements", "blocks remember where they end") {
    auto result = parseText(inFunction("  { x: integer; }"));
    auto& body = bodyOf(result);
    CHECK_EQ(body.endLocation.lineColumn(), "3:1");
    auto* inner = dynamic_cast<bminor::BlockStmt*>(body.statements.at(0).get());
    REQUIRE(inner != nullptr);
    CHECK_EQ(inner->location.lineColumn(), "2:3");
    CHECK_EQ(inner->endLocation.lineColumn(), "2:17");

    auto open = parseText("f: function void () = {\n  x: integer;\n");
    auto* function = dynamic_cast<bminor::FuncDecl*>(open.program->declarations.at(0).get());
    REQUIRE(function != nullptr);
    REQUIRE(function->body != nullptr);
    CHECK_EQ(function->body->endLocation.offset, std::string("f: function void () = {\n  x: integer;\n").size());
}

TEST_CASE("statements", "errors in statement headers") {
    CHECK_EQ(errorsOf(inFunction("if x > 1) return;")),
             std::vector<std::string>{"2:4 expected '(' after 'if' but found identifier 'x'"});
    CHECK_EQ(errorsOf(inFunction("if (x > 1 return;")),
             std::vector<std::string>{"2:11 expected ')' after the if condition but found keyword 'return'"});
    CHECK_EQ(errorsOf(inFunction("for (i = 0, i < 3; i++) {}")),
             std::vector<std::string>{"2:11 expected ';' after the loop initializer but found ','"});
    CHECK_EQ(errorsOf(inFunction("for (i = 0; i < 3) {}")),
             std::vector<std::string>{"2:18 expected ';' after the loop condition but found ')'"});
    CHECK_EQ(errorsOf(inFunction("for (;; i++ {}")),
             std::vector<std::string>{"2:13 expected ')' to close the for header but found '{'"});
}

TEST_CASE("statements", "errors at the end of statements") {
    CHECK_EQ(errorsOf(inFunction("print a b;")),
             std::vector<std::string>{"2:9 expected ';' after the print statement but found identifier 'b'"});
    CHECK_EQ(errorsOf(inFunction("return 1 2;")),
             std::vector<std::string>{"2:10 expected ';' after the return statement but found integer literal 2"});
    CHECK_EQ(errorsOf(inFunction("x = 1\n")),
             std::vector<std::string>{"4:1 expected ';' after the expression but found '}'"});
}

TEST_CASE("statements", "else without a then branch") {
    CHECK_EQ(errorsOf(inFunction("if (a) else b;")),
             std::vector<std::string>{"2:8 expected a statement before 'else'"});
    auto result = parseText(inFunction("if (a) else b;\nc = 1;"));
    CHECK_EQ(result.syntaxErrorCount(), std::size_t{1});
    CHECK_EQ(bodyOf(result).statements.size(), std::size_t{2});
}
