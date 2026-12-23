#include "framework/TestFramework.hpp"
#include "semantic/DeclarationScanner.hpp"
#include "semantic/NameResolver.hpp"
#include "semantic/TypeChecker.hpp"
#include "support/ParseHelpers.hpp"

#include <memory>

using namespace bminor;

namespace {

struct Typed {
    bmtest::ParseResult parsed;
    std::unique_ptr<SymbolTable> table = std::make_unique<SymbolTable>();
    DiagnosticEngine names;
    DiagnosticEngine types;

    std::vector<std::string> messages() const {
        std::vector<std::string> result;
        for (const Diagnostic& diagnostic : types.sortedByPosition()) {
            result.push_back(diagnostic.location.lineColumn() + "+" + std::to_string(diagnostic.length) + " " +
                             diagnostic.code + " " + diagnostic.message);
        }
        return result;
    }
};

Typed typed(const std::string& text) {
    Typed result;
    result.parsed = bmtest::parseText(text);
    DeclarationScanner(*result.table, result.names).scan(*result.parsed.program);
    NameResolver(*result.table, result.names).resolve(*result.parsed.program);
    TypeChecker(*result.table, result.types).check(*result.parsed.program);
    return result;
}

const std::string context = "flag: boolean; n: integer; c: char; s: string; row: array [3] integer; "
                            "grid: array [2] array [3] boolean; "
                            "add: function integer (a: integer, b: integer); "
                            "show: function void (text: string); "
                            "total: function integer (values: array [] integer);\n"
                            "test: function void () = {\n";

struct Outcome {
    std::string type;
    std::vector<std::string> messages;
};

Outcome outcomeOf(const std::string& expression) {
    Typed result = typed(context + expression + ";\n}\n");
    if (result.parsed.diagnostics.hasErrors()) {
        return {"syntax error", {}};
    }
    auto& test = dynamic_cast<FuncDecl&>(*result.parsed.program->declarations.back());
    auto& statement = dynamic_cast<ExprStmt&>(*test.body->statements.at(0));
    return {typeName(*statement.expression->type), result.messages()};
}

std::string typeOfExpression(const std::string& expression) {
    Outcome outcome = outcomeOf(expression);
    return outcome.messages.empty() ? outcome.type : outcome.messages.front();
}

}

TEST_CASE("type checker", "literals") {
    CHECK_EQ(typeOfExpression("42"), "integer");
    CHECK_EQ(typeOfExpression("true"), "boolean");
    CHECK_EQ(typeOfExpression("'x'"), "char");
    CHECK_EQ(typeOfExpression("\"text\""), "string");
}

TEST_CASE("type checker", "arithmetic works only on integers") {
    for (const char* op : {"+", "-", "*", "/", "%", "^"}) {
        CHECK_EQ(typeOfExpression(std::string("n ") + op + " 2"), "integer");
        CHECK_EQ(typeOfExpression(std::string("n ") + op + " c"),
                 std::string("3:3+1 invalid-operand-type operator '") + op +
                     "' needs two integer values but got integer and char");
    }
    CHECK_EQ(typeOfExpression("s + s"),
             "3:3+1 invalid-operand-type operator '+' needs two integer values but got string and string");
}

TEST_CASE("type checker", "ordering works only on integers") {
    for (const char* op : {"<", "<=", ">", ">="}) {
        CHECK_EQ(typeOfExpression(std::string("n ") + op + " 2"), "boolean");
        CHECK_CONTAINS(typeOfExpression(std::string("c ") + op + " 'z'"),
                       "needs two integer values but got char and char");
    }
}

TEST_CASE("type checker", "equality needs two values of one simple type") {
    for (const char* sides : {"n == 1", "flag != true", "c == 'a'", "s == \"a\"", "row[0] == n"}) {
        CHECK_EQ(typeOfExpression(sides), "boolean");
    }
    CHECK_EQ(typeOfExpression("n == c"),
             "3:3+2 invalid-operand-type operator '==' needs two values of the same type which is not void or an "
             "array but got integer and char");
    CHECK_CONTAINS(typeOfExpression("row == row"), "but got array [3] integer and array [3] integer");
    CHECK_CONTAINS(typeOfExpression("show(s) == show(s)"), "but got void and void");
}

TEST_CASE("type checker", "logic works only on booleans") {
    CHECK_EQ(typeOfExpression("flag && n < 3 || !flag"), "boolean");
    CHECK_EQ(typeOfExpression("flag && n"),
             "3:6+2 invalid-operand-type operator '&&' needs two boolean values but got boolean and integer");
    CHECK_EQ(typeOfExpression("1 || 0"),
             "3:3+2 invalid-operand-type operator '||' needs two boolean values but got integer and integer");
}

TEST_CASE("type checker", "unary operators") {
    CHECK_EQ(typeOfExpression("-n"), "integer");
    CHECK_EQ(typeOfExpression("!flag"), "boolean");
    CHECK_EQ(typeOfExpression("-flag"),
             "3:1+1 invalid-operand-type operator '-' needs a value of type integer but got boolean");
    CHECK_EQ(typeOfExpression("!n"),
             "3:1+1 invalid-operand-type operator '!' needs a value of type boolean but got integer");
}

TEST_CASE("type checker", "increment and decrement") {
    CHECK_EQ(typeOfExpression("n++"), "integer");
    CHECK_EQ(typeOfExpression("row[1]--"), "integer");
    CHECK_EQ(typeOfExpression("c++"),
             "3:2+2 invalid-operand-type operator '++' needs a variable of type integer but got char");
}

TEST_CASE("type checker", "assignment needs exactly the same type") {
    CHECK_EQ(typeOfExpression("n = 3"), "integer");
    CHECK_EQ(typeOfExpression("s = \"x\""), "string");
    CHECK_EQ(typeOfExpression("n = row[0] = 4"), "integer");
    CHECK_EQ(typeOfExpression("grid[1][2] = n > 1"), "boolean");
    CHECK_EQ(typeOfExpression("n = \"hi\""),
             "3:5+4 assignment-type-mismatch cannot assign a value of type string to 'n' of type integer");
    CHECK_EQ(typeOfExpression("row[0] = 'a'"),
             "3:10+3 assignment-type-mismatch cannot assign a value of type char to an array element of type "
             "integer");
    CHECK_EQ(typeOfExpression("n = show(s)"),
             "3:5+7 assignment-type-mismatch cannot assign a value of type void to 'n' of type integer");
}

TEST_CASE("type checker", "a whole array cannot be assigned") {
    CHECK_EQ(typeOfExpression("row = row"), "3:1+3 array-assignment a whole array cannot be assigned");
    CHECK_EQ(typeOfExpression("grid[0] = grid[1]"), "3:1+7 array-assignment a whole array cannot be assigned");
}

TEST_CASE("type checker", "calls check the number and the types of the arguments") {
    CHECK_EQ(typeOfExpression("add(1, n)"), "integer");
    CHECK_EQ(typeOfExpression("show(\"x\")"), "void");
    CHECK_EQ(typeOfExpression("total(row)"), "integer");
    CHECK_EQ(typeOfExpression("show()"),
             "3:1+4 wrong-argument-count function 'show' takes 1 argument but 0 were given");
    CHECK_EQ(typeOfExpression("add(1)"), "3:1+3 wrong-argument-count function 'add' takes 2 arguments but 1 was given");
    CHECK_EQ(typeOfExpression("show(65)"),
             "3:6+2 argument-type-mismatch argument 1 of 'show' must be string but is integer");
    CHECK_EQ(typeOfExpression("total(grid)"),
             "3:7+4 argument-type-mismatch argument 1 of 'total' must be array [] integer but is array [2] array "
             "[3] boolean");
}

TEST_CASE("type checker", "every wrong argument is reported") {
    CHECK_EQ(outcomeOf("add('a', \"b\")").messages.size(), std::size_t{2});
}

TEST_CASE("type checker", "only functions can be called and functions can only be called") {
    CHECK_EQ(typeOfExpression("n(1)"),
             "3:1+1 not-a-function 'n' is a variable of type integer and cannot be called");
    CHECK_EQ(typeOfExpression("add + 1"),
             "3:1+3 function-as-value 'add' is a function and can only be called");
}

TEST_CASE("type checker", "indexing") {
    CHECK_EQ(typeOfExpression("row[n]"), "integer");
    CHECK_EQ(typeOfExpression("grid[0]"), "array [3] boolean");
    CHECK_EQ(typeOfExpression("grid[0][1]"), "boolean");
    CHECK_EQ(typeOfExpression("n[0]"),
             "3:1+1 not-an-array only an array can be indexed but this value has type integer");
    CHECK_EQ(typeOfExpression("s[0]"),
             "3:1+1 not-an-array only an array can be indexed but this value has type string");
    CHECK_EQ(typeOfExpression("row[flag]"),
             "3:5+4 invalid-index-type an array index must be integer but is boolean");
}

TEST_CASE("type checker", "one mistake gives one error") {
    CHECK_EQ(outcomeOf("n = -(s + 1) * 2").messages.size(), std::size_t{1});
    CHECK_EQ(outcomeOf("flag = !(n && flag) || n[2]").messages.size(), std::size_t{2});
    CHECK_EQ(outcomeOf("n = missing + 1").messages.size(), std::size_t{0});
    CHECK_EQ(outcomeOf("n = missing(1, 2)").messages.size(), std::size_t{0});
    CHECK_EQ(outcomeOf("add(missing, 1)").messages.size(), std::size_t{0});
    CHECK_EQ(outcomeOf("n = missing + 1").type, "integer");
    CHECK_EQ(outcomeOf("s + 1").type, "<error>");
}

TEST_CASE("type checker", "a hidden name uses the type of the inner symbol") {
    auto result = typed("x: integer = 1;\n"
                        "main: function integer () = {\n"
                        "    x: string = \"inner\";\n"
                        "    x = 2;\n"
                        "    return 0;\n"
                        "}\n");
    CHECK_EQ(result.messages(),
             std::vector<std::string>{
                 "4:9+1 assignment-type-mismatch cannot assign a value of type integer to 'x' of type string"});
}

TEST_CASE("type checker", "arguments are not counted when the parameter list is broken") {
    auto result = typed("f: function integer (a: integer b: integer) = { return a; }\n"
                        "main: function integer () = { return f(1, 2); }\n");
    CHECK(result.parsed.diagnostics.hasErrors());
    CHECK_EQ(result.messages(), std::vector<std::string>{});
}
