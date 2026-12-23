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

std::vector<std::string> messagesIn(const std::string& body, const std::string& returnType = "integer") {
    return typed("f: function " + returnType + " (p: integer) = {\n" + body + "\n}\n").messages();
}

struct UntypedCounter : RecursiveAstVisitor {
    std::size_t untyped = 0;
    std::size_t expressions = 0;

    void count(const Expr& node) {
        ++expressions;
        untyped += node.type ? 0 : 1;
    }
    void visitIdentifier(Identifier& node) override { count(node); }
    void visitIntegerLiteral(IntegerLiteral& node) override { count(node); }
    void visitCharLiteral(CharLiteral& node) override { count(node); }
    void visitStringLiteral(StringLiteral& node) override { count(node); }
    void visitBooleanLiteral(BooleanLiteral& node) override { count(node); }
    void visitBinary(BinaryExpr& node) override { count(node); RecursiveAstVisitor::visitBinary(node); }
    void visitUnary(UnaryExpr& node) override { count(node); RecursiveAstVisitor::visitUnary(node); }
    void visitPostfix(PostfixExpr& node) override { count(node); RecursiveAstVisitor::visitPostfix(node); }
    void visitAssign(AssignExpr& node) override { count(node); RecursiveAstVisitor::visitAssign(node); }
    void visitCall(CallExpr& node) override { count(node); RecursiveAstVisitor::visitCall(node); }
    void visitIndex(IndexExpr& node) override { count(node); RecursiveAstVisitor::visitIndex(node); }
    void visitInitializerList(InitializerList& node) override {
        count(node);
        RecursiveAstVisitor::visitInitializerList(node);
    }
};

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

TEST_CASE("type checker", "initializers need the type of the variable") {
    CHECK_EQ(messagesIn("x: integer = p + 1; ok: boolean = p > 1; return 0;"), std::vector<std::string>{});
    CHECK_EQ(messagesIn("x: integer = \"hi\"; return 0;"),
             std::vector<std::string>{"2:14+4 assignment-type-mismatch cannot initialize 'x' of type integer with a "
                                      "value of type string"});
    CHECK_EQ(messagesIn("x: integer = missing; return 0;"), std::vector<std::string>{});
}

TEST_CASE("type checker", "brace lists follow the type of the array") {
    CHECK_EQ(typed("a: array [3] integer = {1, -2};\n"
                   "b: array [2] array [2] boolean = {{true, false}, {false}};\n")
                 .messages(),
             std::vector<std::string>{});
    CHECK_EQ(typed("a: array [2] integer = {1, 'x', 3};\n").messages(),
             (std::vector<std::string>{
                 "1:28+3 assignment-type-mismatch cannot initialize an element of 'a' of type integer with a value "
                 "of type char",
                 "1:33+1 too-many-initializers an array of size 2 cannot be initialized with 3 values"}));
    CHECK_EQ(typed("a: array [2] array [1] integer = {{1, 2}, 3};\n").messages(),
             (std::vector<std::string>{
                 "1:39+1 too-many-initializers an array of size 1 cannot be initialized with 2 values",
                 "1:43+1 invalid-initializer an element of 'a' has type array [1] integer and can only be "
                 "initialized with a brace list"}));
    CHECK_EQ(typed("n: integer = {1};\n").messages(),
             std::vector<std::string>{
                 "1:14+3 invalid-initializer a brace list can only initialize an array but 'n' has type integer"});
}

TEST_CASE("type checker", "an array cannot be initialized with another array") {
    CHECK_EQ(messagesIn("a: array [2] integer; b: array [2] integer = a; return 0;"),
             std::vector<std::string>{"2:46+1 invalid-initializer 'b' has type array [2] integer and can only be "
                                      "initialized with a brace list"});
}

TEST_CASE("type checker", "global initializers are constant") {
    CHECK_EQ(typed("a: integer = -5; b: char = 'x'; c: string = \"s\"; d: boolean = true;\n").messages(),
             std::vector<std::string>{});
    CHECK_EQ(typed("a: integer = 1;\nb: integer = a;\nc: integer = 1 + 2;\nd: array [1] integer = {a};\n").messages(),
             (std::vector<std::string>{
                 "2:14+1 non-constant-initializer the initial value of a global variable must be a constant",
                 "3:14+5 non-constant-initializer the initial value of a global variable must be a constant",
                 "4:25+1 non-constant-initializer the initial value of a global variable must be a constant"}));
}

TEST_CASE("type checker", "array sizes") {
    CHECK_EQ(typed("a: array [] integer;\n").messages(),
             std::vector<std::string>{"1:4+5 invalid-array-size array 'a' needs a size because only a parameter can "
                                      "leave it out"});
    CHECK_EQ(messagesIn("a: array [p] integer; b: array [0] integer; c: array [-1] char; return 0;"),
             (std::vector<std::string>{
                 "2:11+1 invalid-array-size the size of an array must be a positive integer literal",
                 "2:33+1 invalid-array-size the size of an array must be a positive integer literal",
                 "2:55+2 invalid-array-size the size of an array must be a positive integer literal"}));
    CHECK_EQ(typed("f: function void (a: array [] integer, b: array [4] char);\n").messages(),
             std::vector<std::string>{});
}

TEST_CASE("type checker", "void is only a return type") {
    CHECK_EQ(typed("x: void;\nf: function void (p: void, q: array [] void);\n").messages(),
             (std::vector<std::string>{"1:4+4 invalid-type 'x' cannot hold a value of type void",
                                       "2:22+4 invalid-type parameter 'p' cannot hold a value of type void",
                                       "2:40+4 invalid-type parameter 'q' cannot hold a value of type void"}));
    CHECK_EQ(messagesIn("x: void; print x; x = 1; return 0;").size(), std::size_t{1});
}

TEST_CASE("type checker", "a function cannot return an array") {
    CHECK_EQ(typed("f: function array [2] integer () = { return 1; }\n").messages(),
             std::vector<std::string>{"1:13+5 invalid-type function 'f' cannot return an array"});
}

TEST_CASE("type checker", "conditions are boolean") {
    CHECK_EQ(messagesIn("if (p > 1) print 1; for (;;) print 2; for (; p < 3; p++) print 3; return 0;"),
             std::vector<std::string>{});
    CHECK_EQ(messagesIn("if (p) print 1;\nfor (; p + 1; ) print 2;\nreturn 0;"),
             (std::vector<std::string>{
                 "2:5+1 condition-not-boolean the condition of 'if' must be boolean but is integer",
                 "3:8+5 condition-not-boolean the condition of 'for' must be boolean but is integer"}));
}

TEST_CASE("type checker", "print takes simple values") {
    CHECK_EQ(messagesIn("print 1, 'c', \"s\", true; print; return 0;"), std::vector<std::string>{});
    CHECK_EQ(typed("a: array [2] integer;\nf: function void () = { print a, f(); }\n").messages(),
             (std::vector<std::string>{
                 "2:31+1 invalid-print-type print cannot show a value of type array [2] integer",
                 "2:34+3 invalid-print-type print cannot show a value of type void"}));
}

TEST_CASE("type checker", "return matches the function") {
    CHECK_EQ(messagesIn("return p;"), std::vector<std::string>{});
    CHECK_EQ(messagesIn("return;", "void"), std::vector<std::string>{});
    CHECK_EQ(messagesIn("return p > 1;"),
             std::vector<std::string>{
                 "2:8+5 return-type-mismatch function 'f' must return integer but this value is boolean"});
    CHECK_EQ(messagesIn("return 5;", "void"),
             std::vector<std::string>{
                 "2:8+1 return-type-mismatch function 'f' returns void so it cannot return a value"});
    CHECK_EQ(messagesIn("return;"),
             std::vector<std::string>{"2:1+6 return-type-mismatch function 'f' must return a value of type integer"});
    CHECK_EQ(messagesIn("return missing;"), std::vector<std::string>{});
}

TEST_CASE("type checker", "main returns integer") {
    CHECK_EQ(typed("main: function integer () = { return 0; }\n").messages(), std::vector<std::string>{});
    CHECK_EQ(typed("helper: function void () = { }\n").messages(), std::vector<std::string>{});
    CHECK_EQ(typed("main: function void ();\nmain: function void () = { }\n").messages(),
             std::vector<std::string>{"2:1+4 invalid-main 'main' must be a function that returns integer"});
    CHECK_EQ(typed("main: integer = 1;\n").messages(),
             std::vector<std::string>{"1:1+4 invalid-main 'main' must be a function that returns integer"});
}

TEST_CASE("type checker", "every expression gets a type") {
    auto result = typed("size: integer = -3;\n"
                        "words: array [2] string = {\"a\", \"b\"};\n"
                        "bad: function array [4] integer (q: array [5] char);\n"
                        "main: function integer () = {\n"
                        "    i: integer;\n"
                        "    for (i = 0; i < size && !false; i++) { print words[i], 'c', lost(i, lost); }\n"
                        "    if (i == \"x\") i = {}; else return i ^ 2;\n"
                        "    return main();\n"
                        "}\n");
    UntypedCounter counter;
    result.parsed.program->accept(counter);
    CHECK(counter.expressions > 25);
    CHECK_EQ(counter.untyped, std::size_t{0});
}
