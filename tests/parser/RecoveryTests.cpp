#include "framework/TestFramework.hpp"
#include "parser/Parser.hpp"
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

std::vector<std::string> declarationNames(const bmtest::ParseResult& result) {
    std::vector<std::string> names;
    for (const auto& declaration : result.program->declarations) {
        names.push_back(declaration->name);
    }
    return names;
}

std::string repeated(const std::string& text, std::size_t count) {
    std::string result;
    for (std::size_t i = 0; i < count; ++i) {
        result += text;
    }
    return result;
}

}

TEST_CASE("recovery", "every bad statement in a block is reported") {
    auto result = parseText(inFunction("    x = ;\n"
                                       "    y = 2 +;\n"
                                       "    print z\n"
                                       "    return 1;"));
    CHECK_EQ(result.errors(), (std::vector<std::string>{
                                  "2:9 expected an expression but found ';'",
                                  "3:12 expected an expression but found ';'",
                                  "5:5 expected ';' after the print statement but found keyword 'return'",
                              }));
    CHECK_EQ(bodyOf(result).statements.size(), std::size_t{2});
}

TEST_CASE("recovery", "bad declarations keep their names and the rest is parsed") {
    auto result = parseText("a: integer = ;\n"
                            "b: foo;\n"
                            "c: integer = 3;\n"
                            "d: function void (x integer) = {\n"
                            "    y: integer;\n"
                            "}\n"
                            "e: boolean;\n");
    CHECK_EQ(result.errors(), (std::vector<std::string>{
                                  "1:14 expected an expression but found ';'",
                                  "2:4 expected a type but found identifier 'foo'",
                                  "4:21 expected ':' after the parameter name but found keyword 'integer'",
                              }));
    CHECK_EQ(declarationNames(result), (std::vector<std::string>{"a", "b", "c", "d", "e"}));
}

TEST_CASE("recovery", "an error in a parameter list keeps the function body") {
    auto result = parseText("average: function integer (a: array [] integer n: integer) = {\n  x = ;\n}");
    CHECK_EQ(result.errors(), (std::vector<std::string>{
                                  "1:48 expected ')' to close the parameter list but found identifier 'n'",
                                  "2:7 expected an expression but found ';'",
                              }));
    auto* function = dynamic_cast<bminor::FuncDecl*>(result.program->declarations.at(0).get());
    REQUIRE(function != nullptr);
    REQUIRE_EQ(function->params.size(), std::size_t{2});
    CHECK(function->params[0]->declaredType != nullptr);
    CHECK_EQ(function->params[1]->name, "n");
    CHECK(function->params[1]->declaredType == nullptr);
    CHECK_FALSE(function->isPrototype());
}

TEST_CASE("recovery", "syntax errors caused by a lexical error are not reported") {
    auto result = parseText("mask: boolean = a & b;\nnext: integer;");
    CHECK_EQ(result.errors(), std::vector<std::string>{"1:19 invalid character '&', did you mean '&&'"});
    CHECK_EQ(declarationNames(result), (std::vector<std::string>{"mask", "next"}));

    auto swallowed = parseText("s: string = \"open;\nt: integer;");
    CHECK_EQ(swallowed.errors(), std::vector<std::string>{"1:13 unterminated string literal"});
    CHECK_EQ(declarationNames(swallowed), (std::vector<std::string>{"s", "t"}));
}

TEST_CASE("recovery", "missing semicolon at the end of a line") {
    auto global = parseText("x: integer = 5\ny: integer = 6;");
    CHECK_EQ(global.syntaxErrorCount(), std::size_t{1});
    CHECK_EQ(declarationNames(global), (std::vector<std::string>{"x", "y"}));

    auto local = parseText(inFunction("a = 1\nb = 2;"));
    CHECK_EQ(local.errors(), std::vector<std::string>{"3:1 expected ';' after the expression but found identifier 'b'"});
    CHECK_EQ(bodyOf(local).statements.size(), std::size_t{2});
}

TEST_CASE("recovery", "missing semicolon in the middle of a line") {
    auto result = parseText("x: integer = 5 y: integer = 6;\nz: integer;");
    CHECK_EQ(result.errors(),
             std::vector<std::string>{"1:16 expected ';' after the variable declaration but found identifier 'y'"});
    CHECK_EQ(declarationNames(result), (std::vector<std::string>{"x", "z"}));
}

TEST_CASE("recovery", "errors that follow from the first one are not reported") {
    auto result = parseText(inFunction("  if (a b) x = 1; else y = 2;"));
    CHECK_EQ(result.errors(),
             std::vector<std::string>{"2:9 expected ')' after the if condition but found identifier 'b'"});
    CHECK_EQ(bodyOf(result).statements.size(), std::size_t{1});
}

TEST_CASE("recovery", "an error in a header keeps the statement and its body") {
    auto branch = parseText(inFunction("  if (a b) x = 1; else y = 2;"));
    auto* statement = dynamic_cast<bminor::IfStmt*>(bodyOf(branch).statements.at(0).get());
    REQUIRE(statement != nullptr);
    REQUIRE(statement->condition != nullptr);
    CHECK_EQ(bmtest::bracketed(*statement->condition), "a");
    CHECK(statement->thenBranch != nullptr);
    CHECK(statement->elseBranch != nullptr);

    auto loop = parseText(inFunction("  for (i = 0, i < 3; i++) { print i; }\n  x = 1;"));
    CHECK_EQ(loop.errors(), std::vector<std::string>{"2:13 expected ';' after the loop initializer but found ','"});
    auto& body = bodyOf(loop);
    REQUIRE_EQ(body.statements.size(), std::size_t{2});
    auto* forStatement = dynamic_cast<bminor::ForStmt*>(body.statements[0].get());
    REQUIRE(forStatement != nullptr);
    auto* forBody = dynamic_cast<bminor::BlockStmt*>(forStatement->body.get());
    REQUIRE(forBody != nullptr);
    CHECK_EQ(forBody->statements.size(), std::size_t{1});
}

TEST_CASE("recovery", "header without a closing parenthesis") {
    auto result = parseText(inFunction("  if (x > 1 return 5;\n  y = 2;"));
    CHECK_EQ(result.errors(),
             std::vector<std::string>{"2:13 expected ')' after the if condition but found keyword 'return'"});
    auto* statement = dynamic_cast<bminor::IfStmt*>(bodyOf(result).statements.at(0).get());
    REQUIRE(statement != nullptr);
    CHECK(dynamic_cast<bminor::ReturnStmt*>(statement->thenBranch.get()) != nullptr);
    CHECK_EQ(bodyOf(result).statements.size(), std::size_t{2});
}

TEST_CASE("recovery", "else without if") {
    auto result = parseText(inFunction("  else x = 1;"));
    CHECK_EQ(result.errors(), std::vector<std::string>{"2:3 'else' without a matching 'if'"});
    CHECK_EQ(bodyOf(result).statements.size(), std::size_t{1});
}

TEST_CASE("recovery", "while loop gets a clear error") {
    auto result = parseText(inFunction("  while (i < 3) i++;\n  print i;"));
    CHECK_EQ(result.errors(),
             std::vector<std::string>{"2:3 B-Minor has no while loop, write it as for (; condition ;) instead"});
    auto& body = bodyOf(result);
    REQUIRE_EQ(body.statements.size(), std::size_t{2});
    auto* loop = dynamic_cast<bminor::ForStmt*>(body.statements[0].get());
    REQUIRE(loop != nullptr);
    CHECK_EQ(bmtest::bracketed(*loop->condition), "(i < 3)");
    CHECK(loop->init == nullptr);
}

TEST_CASE("recovery", "while at the top level") {
    CHECK_EQ(errorsOf("while (x) { }\ny: integer;"),
             std::vector<std::string>{"1:1 expected a declaration but found keyword 'while'"});
}

TEST_CASE("recovery", "unclosed block keeps what was parsed") {
    auto result = parseText("f: function void () = {\n  x = 1;\n  print x;\n");
    CHECK_EQ(result.errors(),
             std::vector<std::string>{"4:1 expected '}' to close the block that starts at 1:23 but found end of file"});
    CHECK_EQ(bodyOf(result).statements.size(), std::size_t{2});
}

TEST_CASE("recovery", "forgotten brace before the next function") {
    auto result = parseText("f: function void () = {\n  x = 1;\ng: function void () = {\n}\n");
    CHECK_EQ(result.errors(), (std::vector<std::string>{
                                  "3:21 function definitions cannot be nested inside a block",
                                  "5:1 expected '}' to close the block that starts at 1:23 but found end of file",
                              }));
}

TEST_CASE("recovery", "stray tokens are skipped up to the semicolon") {
    auto result = parseText(inFunction("  ) ] ;\n  x = 1;"));
    CHECK_EQ(result.errors(), std::vector<std::string>{"2:3 expected an expression but found ')'"});
    CHECK_EQ(bodyOf(result).statements.size(), std::size_t{1});
}

TEST_CASE("recovery", "missing parenthesis before a block") {
    auto result = parseText(inFunction("  if (a { x = 1; }\n  y = 2;"));
    CHECK_EQ(result.errors(), std::vector<std::string>{"2:9 expected ')' after the if condition but found '{'"});
    CHECK_EQ(bodyOf(result).statements.size(), std::size_t{2});
}

TEST_CASE("recovery", "stray closing brace at the top level") {
    auto result = parseText("x: integer;\n}\ny: integer;");
    CHECK_EQ(result.errors(), std::vector<std::string>{"2:1 expected a declaration but found '}'"});
    CHECK_EQ(declarationNames(result), (std::vector<std::string>{"x", "y"}));
}

TEST_CASE("recovery", "errors in several functions") {
    auto result = parseText("f: function void () = {\n  x = 1 +;\n}\n"
                            "g: function void () = {\n  print ;;\n  y = (2;\n}\n");
    CHECK_EQ(result.errors(), (std::vector<std::string>{
                                  "2:10 expected an expression but found ';'",
                                  "5:10 expected an expression but found ';'",
                                  "6:9 expected ')' to close the parenthesis but found ';'",
                              }));
    CHECK_EQ(declarationNames(result), (std::vector<std::string>{"f", "g"}));
    CHECK_EQ(result.errorOffsets.size(), std::size_t{3});
}

TEST_CASE("recovery", "lexical and syntax errors together") {
    auto result = parseText("x: integer = 5 @ 6;\ny: string = \"open;\nz: integer;");
    CHECK_EQ(result.diagnostics.count(bminor::DiagnosticKind::LexicalError), std::size_t{2});
    CHECK_EQ(result.syntaxErrorCount(), std::size_t{0});
    CHECK_EQ(declarationNames(result), (std::vector<std::string>{"x", "y", "z"}));
}

TEST_CASE("recovery", "deep nesting is an error and not a crash") {
    auto parens = parseText(inFunction("x = " + repeated("(", 10000) + "1" + repeated(")", 10000) + ";\ny = 2;"));
    REQUIRE_EQ(parens.syntaxErrorCount(), std::size_t{1});
    CHECK_CONTAINS(parens.errors()[0], "the program is nested too deeply, the limit is 500 levels");
    CHECK_EQ(bodyOf(parens).statements.size(), std::size_t{1});

    auto unary = parseText(inFunction("x = " + repeated("-", 10000) + "1;"));
    CHECK_EQ(unary.syntaxErrorCount(), std::size_t{1});

    auto blocks = parseText(inFunction(repeated("{", 5000) + repeated("}", 5000)));
    REQUIRE(blocks.syntaxErrorCount() >= 1);
    CHECK_CONTAINS(blocks.errors()[0], "nested too deeply");

    auto types = parseText("a: " + repeated("array [] ", 5000) + "integer;");
    CHECK_EQ(types.syntaxErrorCount(), std::size_t{1});
}

TEST_CASE("recovery", "very long operator chains are an error and not a crash") {
    auto sum = parseText(inFunction("x = 1" + repeated(" + 1", 10000) + ";\ny = 2;"));
    REQUIRE_EQ(sum.syntaxErrorCount(), std::size_t{1});
    CHECK_CONTAINS(sum.errors()[0], "the expression is too long");
    CHECK_EQ(bodyOf(sum).statements.size(), std::size_t{1});

    auto indexes = parseText(inFunction("x = a" + repeated("[0]", 10000) + ";"));
    CHECK_EQ(indexes.syntaxErrorCount(), std::size_t{1});
}

TEST_CASE("recovery", "reasonable nesting is accepted") {
    auto parens = parseText(inFunction("x = " + repeated("(", 200) + "1" + repeated(")", 200) + ";"));
    CHECK_FALSE(parens.diagnostics.hasErrors());
    auto blocks = parseText(inFunction(repeated("{", 200) + repeated("}", 200)));
    CHECK_FALSE(blocks.diagnostics.hasErrors());
    auto sum = parseText(inFunction("x = 1" + repeated(" + 1", 300) + ";"));
    CHECK_FALSE(sum.diagnostics.hasErrors());
}

TEST_CASE("recovery", "a variable with a broken value keeps its name and type") {
    auto result = parseText(inFunction("  x: integer = ;\n  y: array [3 integer;\n  z: integer = 1;"));
    CHECK_EQ(result.syntaxErrorCount(), std::size_t{2});
    auto& body = bodyOf(result);
    REQUIRE_EQ(body.statements.size(), std::size_t{3});
    auto variableAt = [&body](std::size_t index) {
        auto& statement = dynamic_cast<bminor::DeclStmt&>(*body.statements[index]);
        return dynamic_cast<bminor::VarDecl*>(statement.declaration.get());
    };
    REQUIRE(variableAt(0) != nullptr);
    CHECK_EQ(variableAt(0)->name, "x");
    CHECK(variableAt(0)->declaredType != nullptr);
    CHECK(variableAt(0)->initializer == nullptr);
    REQUIRE(variableAt(1) != nullptr);
    CHECK_EQ(variableAt(1)->name, "y");
    CHECK(variableAt(1)->declaredType == nullptr);
    CHECK(variableAt(2)->initializer != nullptr);
}

TEST_CASE("recovery", "a function with a broken return type keeps its parameters and body") {
    for (const char* header :
         {"f: function foo (a: integer)", "f: function (a: integer)", "f: function array [2 char (a: integer)"}) {
        auto result = parseText(std::string(header) + " = {\n  print a;\n}\ng: integer;\n");
        CHECK_EQ(result.syntaxErrorCount(), std::size_t{1});
        REQUIRE_EQ(declarationNames(result), (std::vector<std::string>{"f", "g"}));
        auto* function = dynamic_cast<bminor::FuncDecl*>(result.program->declarations[0].get());
        REQUIRE(function != nullptr);
        CHECK(function->hasBrokenHeader);
        CHECK_EQ(function->params.size(), std::size_t{1});
        CHECK_EQ(bodyOf(result).statements.size(), std::size_t{1});
    }
}

TEST_CASE("recovery", "the names of a broken parameter list are kept") {
    auto namesOf = [](const std::string& params) {
        auto result = parseText("f: function void (" + params + ") = { }");
        std::string names;
        for (const auto& param : dynamic_cast<bminor::FuncDecl&>(*result.program->declarations.at(0)).params) {
            names += param->name + " ";
        }
        return names;
    };
    CHECK_EQ(namesOf("a: , b: integer"), "a b ");
    CHECK_EQ(namesOf("a: integer, b integer, c: array [2 char"), "a b c ");
    CHECK_EQ(namesOf("a: foo, b: integer"), "a b ");
    CHECK_EQ(namesOf(", "), "");
}
