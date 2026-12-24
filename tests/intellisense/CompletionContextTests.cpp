#include "framework/TestFramework.hpp"
#include "intellisense/CompletionContext.hpp"
#include "support/ParseHelpers.hpp"

using namespace bminor;

namespace {

CompletionContext contextAt(std::string text) {
    std::size_t cursor = text.find('|');
    text.erase(cursor, 1);
    return completionContextAt(bmtest::parseText(text).tokens, cursor);
}

std::string expectationText(const Expectation& expected) {
    switch (expected.source) {
    case Expectation::Source::KnownType:
        return " expects " + typeName(*expected.type);
    case Expectation::Source::Argument:
        return " " + std::to_string(expected.number) + " of " + expected.name;
    case Expectation::Source::Variable:
        return " assigns " + expected.name + (expected.number > 0 ? " depth " + std::to_string(expected.number) : "");
    case Expectation::Source::Return:
        return " returns";
    case Expectation::Source::Nothing:
        break;
    }
    return "";
}

std::string shape(const std::string& text) {
    CompletionContext context = contextAt(text);
    std::string prefix = context.prefix.empty() ? "" : " '" + context.prefix + "'";
    switch (context.kind) {
    case ContextKind::Statement:
        return "statement" + prefix;
    case ContextKind::Expression:
        return "expression" + expectationText(context.expected) + prefix;
    case ContextKind::Argument:
        return "argument" + expectationText(context.expected) + prefix;
    case ContextKind::Type:
        switch (context.typePlace) {
        case TypePlace::Declaration:
            return "type" + prefix;
        case TypePlace::Parameter:
            return "parameter type" + prefix;
        case TypePlace::Return:
            return "return type" + prefix;
        case TypePlace::Element:
            break;
        }
        return "element type" + prefix;
    case ContextKind::None:
        break;
    }
    return "none";
}

std::string inBody(const std::string& statement) {
    return shape("f: function integer (a: integer) = {\n" + statement);
}

}

TEST_CASE("completion context", "the start of a statement") {
    CHECK_EQ(inBody("|"), "statement");
    CHECK_EQ(inBody("x = 1; |"), "statement");
    CHECK_EQ(inBody("x = 1; to| }"), "statement 'to'");
    CHECK_EQ(inBody("{ } |"), "statement");
    CHECK_EQ(inBody("if (a > 1) |"), "statement");
    CHECK_EQ(inBody("if (a > 1) x = 1; else |"), "statement");
    CHECK_EQ(inBody("for (;;) |"), "statement");
}

TEST_CASE("completion context", "the prefix ends at the cursor") {
    CHECK_EQ(inBody("res|ult = 1;"), "statement 'res'");
    CHECK_EQ(inBody("x = for|"), "expression assigns x 'for'");
    CHECK_EQ(inBody("|result = 1;"), "statement");
}

TEST_CASE("completion context", "expressions know which type is expected") {
    CHECK_EQ(inBody("x = |"), "expression assigns x");
    CHECK_EQ(inBody("x[1][a[2]] = |"), "expression assigns x depth 2");
    CHECK_EQ(inBody("x: boolean = |"), "expression expects boolean");
    CHECK_EQ(inBody("return |"), "expression returns");
    CHECK_EQ(inBody("return a + |"), "expression expects integer");
    CHECK_EQ(inBody("ok = !|"), "expression expects boolean");
    CHECK_EQ(inBody("ok = a > 1 && f|"), "expression expects boolean 'f'");
    CHECK_EQ(inBody("ok = a == |"), "expression");
    CHECK_EQ(inBody("x[|"), "expression expects integer");
    CHECK_EQ(inBody("print |"), "expression");
    CHECK_EQ(inBody("print a, |"), "expression");
}

TEST_CASE("completion context", "conditions expect a boolean") {
    CHECK_EQ(inBody("if (|"), "expression expects boolean");
    CHECK_EQ(inBody("for (|"), "expression");
    CHECK_EQ(inBody("for (i = 0; |"), "expression expects boolean");
    CHECK_EQ(inBody("for (i = 0; i < 3; |"), "expression");
}

TEST_CASE("completion context", "arguments know their function and position") {
    CHECK_EQ(inBody("add(|"), "argument 0 of add");
    CHECK_EQ(inBody("add(1, |)"), "argument 1 of add");
    CHECK_EQ(inBody("add(1, co|"), "argument 1 of add 'co'");
    CHECK_EQ(inBody("add(g(1, 2), (3 + 4), |"), "argument 2 of add");
    CHECK_EQ(inBody("add(g(1, |"), "argument 1 of g");
    CHECK_EQ(inBody("x = add(1, a[|"), "expression expects integer");
}

TEST_CASE("completion context", "places that need a type") {
    CHECK_EQ(shape("x: |"), "type");
    CHECK_EQ(shape("x: int|"), "type 'int'");
    CHECK_EQ(inBody("x: |"), "type");
    CHECK_EQ(shape("f: function |"), "return type");
    CHECK_EQ(shape("f: function integer (a: |"), "parameter type");
    CHECK_EQ(shape("f: function integer (a: integer, b: bo|) = { }"), "parameter type 'bo'");
    CHECK_EQ(shape("x: array [3] |"), "element type");
}

TEST_CASE("completion context", "array initializers expect the element type") {
    CHECK_EQ(inBody("x: array [2] char = {|"), "expression expects char");
    CHECK_EQ(inBody("x: array [2] array [2] char = {{'a', |"), "expression expects char");
    CHECK_EQ(inBody("x: array [2] char = {'a', 'b'} |"), "none");
}

TEST_CASE("completion context", "places without suggestions") {
    CHECK_EQ(shape("|"), "none");
    CHECK_EQ(shape("x: integer = 1;\n|"), "none");
    CHECK_EQ(shape("x: integer = |"), "none");
    CHECK_EQ(shape("f: function integer (|"), "none");
    CHECK_EQ(shape("f: function integer () = |"), "none");
    CHECK_EQ(shape("x: array [|"), "none");
    CHECK_EQ(inBody("x |"), "none");
    CHECK_EQ(inBody("x = 1|"), "none");
    CHECK_EQ(inBody("x = f(1) |"), "none");
    CHECK_EQ(inBody("cou|nt: integer;"), "none");
    CHECK_EQ(inBody("x: array [2] char = |"), "none");
    CHECK_EQ(inBody("return a; } |"), "none");
}

TEST_CASE("completion context", "strings and comments have no suggestions") {
    CHECK_EQ(inBody("x = \"ab|c\";"), "none");
    CHECK_EQ(inBody("x = \"abc|"), "none");
    CHECK_EQ(inBody("x = 'a|';"), "none");
    CHECK_EQ(inBody("// note |"), "none");
    CHECK_EQ(inBody("/* note | */"), "none");
    CHECK_EQ(inBody("/* note */ |"), "statement");
    CHECK_EQ(inBody("// note\n|"), "statement");
}

TEST_CASE("completion context", "earlier mistakes do not confuse a new statement") {
    CHECK_EQ(inBody("x = (a + b;\n|"), "statement");
    CHECK_EQ(inBody("add(1, 2;\ny = |"), "expression assigns y");
    CHECK_EQ(inBody("for (i = 0; i < 3; i++ { x = 1; |"), "statement");
    CHECK_EQ(inBody("x = 5 @ 3;\n|"), "statement");
}
