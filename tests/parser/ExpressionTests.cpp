#include "framework/TestFramework.hpp"
#include "parser/Parser.hpp"
#include "support/ParseHelpers.hpp"

using bmtest::expressionShape;

TEST_CASE("expressions", "multiplication binds tighter than addition") {
    CHECK_EQ(expressionShape("a + b * c"), "(a + (b * c))");
    CHECK_EQ(expressionShape("a * b + c"), "((a * b) + c)");
    CHECK_EQ(expressionShape("2 * -3"), "(2 * (-3))");
}

TEST_CASE("expressions", "left associative levels") {
    CHECK_EQ(expressionShape("a - b - c"), "((a - b) - c)");
    CHECK_EQ(expressionShape("a / b % c"), "((a / b) % c)");
    CHECK_EQ(expressionShape("a < b == c"), "((a < b) == c)");
    CHECK_EQ(expressionShape("a && b && c"), "((a && b) && c)");
}

TEST_CASE("expressions", "power is right associative and above multiplication") {
    CHECK_EQ(expressionShape("a ^ b ^ c"), "(a ^ (b ^ c))");
    CHECK_EQ(expressionShape("a ^ b * c"), "((a ^ b) * c)");
    CHECK_EQ(expressionShape("a * b ^ c"), "(a * (b ^ c))");
}

TEST_CASE("expressions", "unary operators bind tighter than power") {
    CHECK_EQ(expressionShape("-a ^ b"), "((-a) ^ b)");
    CHECK_EQ(expressionShape("a ^ -b"), "(a ^ (-b))");
    CHECK_EQ(expressionShape("- -a"), "(-(-a))");
    CHECK_EQ(expressionShape("!a && b"), "((!a) && b)");
    CHECK_EQ(expressionShape("!!a"), "(!(!a))");
}

TEST_CASE("expressions", "logical and binds tighter than logical or as in C") {
    CHECK_EQ(expressionShape("a || b && c"), "(a || (b && c))");
    CHECK_EQ(expressionShape("a && b || c"), "((a && b) || c)");
    CHECK_EQ(expressionShape("a || b && c || d"), "((a || (b && c)) || d)");
    CHECK_EQ(expressionShape("a || b || c"), "((a || b) || c)");
    CHECK_EQ(expressionShape("!a && b || c"), "(((!a) && b) || c)");
}

TEST_CASE("expressions", "relational operators bind tighter than equality as in C") {
    CHECK_EQ(expressionShape("a == b < c"), "(a == (b < c))");
    CHECK_EQ(expressionShape("a < b == c > d"), "((a < b) == (c > d))");
    CHECK_EQ(expressionShape("a != b >= c"), "(a != (b >= c))");
    CHECK_EQ(expressionShape("a == b != c"), "((a == b) != c)");
    CHECK_EQ(expressionShape("a < b <= c"), "((a < b) <= c)");
}

TEST_CASE("expressions", "equality binds tighter than logical and") {
    CHECK_EQ(expressionShape("a && b == c"), "(a && (b == c))");
    CHECK_EQ(expressionShape("a == b && c != d || e"), "(((a == b) && (c != d)) || e)");
}

TEST_CASE("expressions", "comparison is below arithmetic and above logic") {
    CHECK_EQ(expressionShape("a + b < c * d"), "((a + b) < (c * d))");
    CHECK_EQ(expressionShape("a < b && c != d"), "((a < b) && (c != d))");
    CHECK_EQ(expressionShape("a <= b || c >= d"), "((a <= b) || (c >= d))");
}

TEST_CASE("expressions", "assignment is lowest and right associative") {
    CHECK_EQ(expressionShape("x = y = z"), "(x = (y = z))");
    CHECK_EQ(expressionShape("a = b || c && d"), "(a = (b || (c && d)))");
    CHECK_EQ(expressionShape("a = b = c"), "(a = (b = c))");
    CHECK_EQ(expressionShape("x = y + 1 == z"), "(x = ((y + 1) == z))");
    CHECK_EQ(expressionShape("m[i][j] = f(g(x))"), "(m[i][j] = f(g(x)))");
    CHECK_EQ(expressionShape("(a) = 1"), "(a = 1)");
}

TEST_CASE("expressions", "parentheses override precedence") {
    CHECK_EQ(expressionShape("(a + b) * c"), "((a + b) * c)");
    CHECK_EQ(expressionShape("(a ^ b) ^ c"), "((a ^ b) ^ c)");
    CHECK_EQ(expressionShape("((((x))))"), "x");
}

TEST_CASE("expressions", "postfix increment and decrement") {
    CHECK_EQ(expressionShape("x--"), "(x--)");
    CHECK_EQ(expressionShape("a[i]++"), "(a[i]++)");
    CHECK_EQ(expressionShape("-x++"), "(-(x++))");
    CHECK_EQ(expressionShape("x++ + y"), "((x++) + y)");
    CHECK_EQ(expressionShape("a+++b"), "((a++) + b)");
}

TEST_CASE("expressions", "increment shares the postfix level with calls and indexing") {
    CHECK_EQ(expressionShape("a++[i]"), "(a++)[i]");
    CHECK_EQ(expressionShape("a[i]--[j]"), "(a[i]--)[j]");
    CHECK_EQ(expressionShape("-a[i]++ ^ 2"), "((-(a[i]++)) ^ 2)");
    CHECK_EQ(expressionShape("x++(1)"), "error 2:4 only a function name can be called");
}

TEST_CASE("expressions", "calls and indexing") {
    CHECK_EQ(expressionShape("f()"), "f()");
    CHECK_EQ(expressionShape("f(a, b + 1)[2]"), "f(a, (b + 1))[2]");
    CHECK_EQ(expressionShape("a[b[c]]"), "a[b[c]]");
    CHECK_EQ(expressionShape("f(x = 1)"), "f((x = 1))");
}

TEST_CASE("expressions", "literals") {
    CHECK_EQ(expressionShape("x = 'a'"), "(x = 'a')");
    CHECK_EQ(expressionShape("x = '\\n'"), "(x = '\\n')");
    CHECK_EQ(expressionShape("s = \"hi\\n\""), "(s = \"hi\\n\")");
    CHECK_EQ(expressionShape("b = true || false"), "(b = (true || false))");
    CHECK_EQ(expressionShape("n = 9223372036854775807"), "(n = 9223372036854775807)");
}

TEST_CASE("expressions", "assignment target must be a variable or array element") {
    CHECK_EQ(expressionShape("1 = x"), "error 2:3 the left side of '=' must be a variable or an array element");
    CHECK_EQ(expressionShape("a + b = c"), "error 2:7 the left side of '=' must be a variable or an array element");
    CHECK_EQ(expressionShape("f() = 2"), "error 2:5 the left side of '=' must be a variable or an array element");
}

TEST_CASE("expressions", "increment needs a variable or array element") {
    CHECK_EQ(expressionShape("f(x)++"), "error 2:5 '++' can only be applied to a variable or an array element");
    CHECK_EQ(expressionShape("x++--"), "error 2:4 '--' can only be applied to a variable or an array element");
    CHECK_EQ(expressionShape("5--"), "error 2:2 '--' can only be applied to a variable or an array element");
}

TEST_CASE("expressions", "only names can be called") {
    CHECK_EQ(expressionShape("a[0](1)"), "error 2:5 only a function name can be called");
    CHECK_EQ(expressionShape("(f)(1)"), "f(1)");
    CHECK_EQ(expressionShape("f(1)(2)"), "error 2:5 only a function name can be called");
}

TEST_CASE("expressions", "malformed expressions") {
    CHECK_EQ(expressionShape("--x"), "error 2:1 expected an expression but found '--'");
    CHECK_EQ(expressionShape("x = "), "error 2:5 expected an expression but found ';'");
    CHECK_EQ(expressionShape("f(1,)"), "error 2:5 expected an expression but found ')'");
    CHECK_EQ(expressionShape("a[1"), "error 2:4 expected ']' to close the array index but found ';'");
    CHECK_EQ(expressionShape("(a + b"), "error 2:7 expected ')' to close the parenthesis but found ';'");
    CHECK_EQ(expressionShape("f(a b)"), "error 2:5 expected ')' to close the argument list but found identifier 'b'");
    CHECK_EQ(expressionShape("a * / b"), "error 2:5 expected an expression but found '/'");
}

namespace {

struct ParsedStatement {
    bmtest::ParseResult result;
    bminor::Expr* expression = nullptr;
};

ParsedStatement parseStatementExpression(const std::string& line) {
    ParsedStatement parsed{bmtest::parseText("f: function void () = {\n" + line + "\n}"), nullptr};
    auto* function = dynamic_cast<bminor::FuncDecl*>(parsed.result.program->declarations.at(0).get());
    if (function != nullptr && function->body != nullptr && !function->body->statements.empty()) {
        if (auto* statement = dynamic_cast<bminor::ExprStmt*>(function->body->statements[0].get())) {
            parsed.expression = statement->expression.get();
        }
    }
    return parsed;
}

}

TEST_CASE("expressions", "node locations are the first token and operators keep their own position") {
    auto parsed = parseStatementExpression("  total = n * fact(n - 1);");
    REQUIRE_EQ(parsed.result.syntaxErrorCount(), std::size_t{0});
    auto* assign = dynamic_cast<bminor::AssignExpr*>(parsed.expression);
    REQUIRE(assign != nullptr);
    CHECK_EQ(assign->location.lineColumn(), "2:3");
    CHECK_EQ(assign->operatorLocation.lineColumn(), "2:9");
    auto* product = dynamic_cast<bminor::BinaryExpr*>(assign->value.get());
    REQUIRE(product != nullptr);
    CHECK_EQ(product->location.lineColumn(), "2:11");
    CHECK_EQ(product->operatorLocation.lineColumn(), "2:13");
    CHECK_EQ(product->left->location.lineColumn(), "2:11");
    CHECK_EQ(product->right->location.lineColumn(), "2:15");
}

TEST_CASE("expressions", "a parenthesized operand starts at the parenthesis") {
    auto parsed = parseStatementExpression("  y = (a + b) * c;");
    auto* assign = dynamic_cast<bminor::AssignExpr*>(parsed.expression);
    REQUIRE(assign != nullptr);
    CHECK_EQ(assign->operatorLocation.lineColumn(), "2:5");
    auto* product = dynamic_cast<bminor::BinaryExpr*>(assign->value.get());
    REQUIRE(product != nullptr);
    CHECK_EQ(product->location.lineColumn(), "2:7");
    CHECK_EQ(product->operatorLocation.lineColumn(), "2:15");
    auto* sum = dynamic_cast<bminor::BinaryExpr*>(product->left.get());
    REQUIRE(sum != nullptr);
    CHECK_EQ(sum->location.lineColumn(), "2:8");
    CHECK_EQ(sum->operatorLocation.lineColumn(), "2:10");
}

TEST_CASE("expressions", "index and postfix nodes start at the indexed name") {
    auto parsed = parseStatementExpression("  m[i][j]++;");
    auto* increment = dynamic_cast<bminor::PostfixExpr*>(parsed.expression);
    REQUIRE(increment != nullptr);
    CHECK_EQ(increment->location.lineColumn(), "2:3");
    CHECK_EQ(increment->operatorLocation.lineColumn(), "2:10");
    auto* outer = dynamic_cast<bminor::IndexExpr*>(increment->operand.get());
    REQUIRE(outer != nullptr);
    CHECK_EQ(outer->location.lineColumn(), "2:3");
    CHECK_EQ(outer->operatorLocation.lineColumn(), "2:7");
    auto* inner = dynamic_cast<bminor::IndexExpr*>(outer->array.get());
    REQUIRE(inner != nullptr);
    CHECK_EQ(inner->location.lineColumn(), "2:3");
    CHECK_EQ(inner->operatorLocation.lineColumn(), "2:4");
}

TEST_CASE("expressions", "power and call nodes start at their first token") {
    auto parsed = parseStatementExpression("  z = (f)(2) ^ 3;");
    auto* assign = dynamic_cast<bminor::AssignExpr*>(parsed.expression);
    REQUIRE(assign != nullptr);
    auto* power = dynamic_cast<bminor::BinaryExpr*>(assign->value.get());
    REQUIRE(power != nullptr);
    CHECK_EQ(power->location.lineColumn(), "2:7");
    CHECK_EQ(power->operatorLocation.lineColumn(), "2:14");
    auto* call = dynamic_cast<bminor::CallExpr*>(power->left.get());
    REQUIRE(call != nullptr);
    CHECK_EQ(call->location.lineColumn(), "2:7");
    CHECK_EQ(call->callee->location.lineColumn(), "2:8");
}

TEST_CASE("expressions", "every expression knows its length in the source") {
    auto parsed = parseStatementExpression("  total = (a + b) * f(-n, x[2]) ;");
    auto* assign = dynamic_cast<bminor::AssignExpr*>(parsed.expression);
    REQUIRE(assign != nullptr);
    CHECK_EQ(assign->length, std::string("total = (a + b) * f(-n, x[2])").size());
    CHECK_EQ(assign->target->length, std::string("total").size());
    auto* product = dynamic_cast<bminor::BinaryExpr*>(assign->value.get());
    REQUIRE(product != nullptr);
    CHECK_EQ(product->length, std::string("(a + b) * f(-n, x[2])").size());
    CHECK_EQ(product->left->length, std::string("a + b").size());
    auto* call = dynamic_cast<bminor::CallExpr*>(product->right.get());
    REQUIRE(call != nullptr);
    CHECK_EQ(call->length, std::string("f(-n, x[2])").size());
    CHECK_EQ(call->callee->length, std::size_t{1});
    CHECK_EQ(call->arguments[0]->length, std::size_t{2});
    CHECK_EQ(call->arguments[1]->length, std::string("x[2]").size());
}

TEST_CASE("expressions", "literals and brace lists have the length of their source text") {
    auto result = bmtest::parseText("a: array [2] string = { \"x\\n\", \"\" };\n"
                                    "c: char = '\\0';\n"
                                    "b: boolean = false;\n");
    REQUIRE_EQ(result.syntaxErrorCount(), std::size_t{0});
    auto initializerAt = [&](std::size_t index) -> const bminor::Expr& {
        return *dynamic_cast<bminor::VarDecl&>(*result.program->declarations.at(index)).initializer;
    };
    CHECK_EQ(initializerAt(0).length, std::string("{ \"x\\n\", \"\" }").size());
    CHECK_EQ(dynamic_cast<const bminor::InitializerList&>(initializerAt(0)).elements[0]->length, std::size_t{5});
    CHECK_EQ(initializerAt(1).length, std::size_t{4});
    CHECK_EQ(initializerAt(2).length, std::size_t{5});
}

TEST_CASE("expressions", "operator errors still point at the operator") {
    CHECK_EQ(expressionShape("x + 1 = 2"), "error 2:7 the left side of '=' must be a variable or an array element");
    CHECK_EQ(expressionShape("(x)++++"), "error 2:6 '++' can only be applied to a variable or an array element");
}

TEST_CASE("expressions", "assignable expressions") {
    auto result = bmtest::parseText("f: function void () = {\n  a[1];\n  b;\n  c + 1;\n}");
    auto* function = dynamic_cast<bminor::FuncDecl*>(result.program->declarations.at(0).get());
    REQUIRE(function != nullptr);
    auto expressionAt = [&](std::size_t index) -> const bminor::Expr& {
        return *dynamic_cast<bminor::ExprStmt&>(*function->body->statements.at(index)).expression;
    };
    CHECK(bminor::isAssignable(expressionAt(0)));
    CHECK(bminor::isAssignable(expressionAt(1)));
    CHECK_FALSE(bminor::isAssignable(expressionAt(2)));
}
