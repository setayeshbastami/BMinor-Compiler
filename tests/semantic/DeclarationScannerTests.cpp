#include "framework/TestFramework.hpp"
#include "semantic/DeclarationScanner.hpp"
#include "support/ParseHelpers.hpp"

#include <memory>

using namespace bminor;

namespace {

struct Scanned {
    bmtest::ParseResult parsed;
    std::unique_ptr<SymbolTable> table = std::make_unique<SymbolTable>();
    DiagnosticEngine semantic;

    const Symbol& symbol(const std::string& name) const {
        const Symbol* found = table->global().find(name);
        if (found == nullptr) {
            throw std::runtime_error("no symbol named " + name);
        }
        return *found;
    }

    std::vector<std::string> errors() const {
        std::vector<std::string> result;
        for (const Diagnostic& diagnostic : semantic.sortedByPosition()) {
            result.push_back(diagnostic.location.lineColumn() + " " + diagnostic.code + " " + diagnostic.message);
        }
        return result;
    }
};

Scanned scan(const std::string& text) {
    Scanned result;
    result.parsed = bmtest::parseText(text);
    DeclarationScanner(*result.table, result.semantic).scan(*result.parsed.program);
    return result;
}

std::vector<std::string> globalNames(const Scanned& scanned) {
    std::vector<std::string> names;
    for (const auto& symbol : scanned.table->global().symbols) {
        names.push_back(std::string(symbolKindName(symbol->kind)) + " " + symbol->name + " : " +
                        typeName(*symbol->type));
    }
    return names;
}

const std::string twoPassExample = "g: integer = 1;\n"
                                   "square: function integer (n: integer);\n"
                                   "\n"
                                   "main: function integer () = {\n"
                                   "    x: integer = square(g);\n"
                                   "    y: integer = sum(x, 3);\n"
                                   "    return y;\n"
                                   "}\n"
                                   "\n"
                                   "sum: function integer (a: integer, b: integer) = {\n"
                                   "    return a + b;\n"
                                   "}\n";

}

TEST_CASE("declaration scan", "every global name is collected before any body") {
    auto scanned = scan(twoPassExample);
    CHECK(scanned.semantic.count() == 0);
    CHECK_EQ(globalNames(scanned), (std::vector<std::string>{"variable g : integer",
                                                             "function square : (integer) -> integer",
                                                             "function main : () -> integer",
                                                             "function sum : (integer, integer) -> integer"}));
    CHECK_EQ(scanned.symbol("sum").location.lineColumn(), "10:1");
    CHECK(scanned.symbol("sum").isGlobal());
}

TEST_CASE("declaration scan", "a prototype alone stays a prototype") {
    auto scanned = scan(twoPassExample);
    const Symbol& square = scanned.symbol("square");
    CHECK(square.isPrototypeOnly());
    REQUIRE(square.prototypeLocation.has_value());
    CHECK_EQ(square.prototypeLocation->lineColumn(), "2:1");
    CHECK_FALSE(scanned.symbol("main").isPrototypeOnly());
    CHECK_FALSE(scanned.symbol("main").prototypeLocation.has_value());
}

TEST_CASE("declaration scan", "a definition after its prototype completes the same symbol") {
    auto scanned = scan("f: function integer (x: integer);\n"
                        "f: function integer (y: integer) = { return y; }\n");
    CHECK(scanned.semantic.count() == 0);
    REQUIRE_EQ(scanned.table->global().symbols.size(), std::size_t{1});
    const Symbol& f = scanned.symbol("f");
    CHECK(f.isDefined);
    CHECK_EQ(f.location.lineColumn(), "2:1");
    CHECK_EQ(f.prototypeLocation->lineColumn(), "1:1");
    auto* definition = scanned.parsed.program->declarations[1].get();
    CHECK(f.declaration == definition);
}

TEST_CASE("declaration scan", "extra prototypes before or after the definition are fine") {
    auto scanned = scan("f: function void ();\n"
                        "f: function void ();\n"
                        "f: function void () = { }\n"
                        "f: function void ();\n");
    CHECK(scanned.semantic.count() == 0);
    CHECK(scanned.symbol("f").isDefined);
    CHECK_EQ(scanned.symbol("f").location.lineColumn(), "3:1");
    CHECK_EQ(scanned.symbol("f").prototypeLocation->lineColumn(), "1:1");
}

TEST_CASE("declaration scan", "a function defined twice") {
    auto scanned = scan("f: function void () = { }\nf: function void () = { }\n");
    CHECK_EQ(scanned.errors(),
             std::vector<std::string>{"2:1 duplicate-declaration function 'f' is already defined at 1:1"});
    CHECK_EQ(scanned.symbol("f").location.lineColumn(), "1:1");
}

TEST_CASE("declaration scan", "a global variable declared twice") {
    auto scanned = scan("x: integer;\nx: boolean = true;\n");
    CHECK_EQ(scanned.errors(),
             std::vector<std::string>{"2:1 duplicate-declaration 'x' is already declared as a variable at 1:1"});
    CHECK(scanned.symbol("x").type->kind == TypeKind::Integer);
}

TEST_CASE("declaration scan", "a variable and a function cannot share a global name") {
    auto first = scan("count: integer;\ncount: function integer ();\n");
    CHECK_EQ(first.errors(),
             std::vector<std::string>{"2:1 duplicate-declaration 'count' is already declared as a variable at 1:1"});
    auto second = scan("count: function integer ();\ncount: integer;\n");
    CHECK_EQ(second.errors(),
             std::vector<std::string>{"2:1 duplicate-declaration 'count' is already declared as a function at 1:1"});
}

TEST_CASE("declaration scan", "a definition that does not match its prototype") {
    auto returns = scan("f: function integer (x: integer);\nf: function boolean (x: integer) = { return true; }\n");
    CHECK_EQ(returns.errors(), std::vector<std::string>{"2:1 conflicting-declaration function 'f' is declared here as "
                                                        "(integer) -> boolean but as (integer) -> integer at 1:1"});
    CHECK(returns.symbol("f").isPrototypeOnly());

    auto params = scan("g: function void (a: integer, b: char);\ng: function void (a: integer) = { }\n");
    CHECK_EQ(params.errors(), std::vector<std::string>{"2:1 conflicting-declaration function 'g' is declared here as "
                                                       "(integer) -> void but as (integer, char) -> void at 1:1"});
}

TEST_CASE("declaration scan", "array parameters match whatever their size") {
    auto scanned = scan("f: function void (a: array [] integer);\nf: function void (a: array [] integer) = { }\n");
    CHECK(scanned.semantic.count() == 0);
}

TEST_CASE("declaration scan", "globals know whether they have an initializer") {
    auto scanned = scan("a: integer = 3;\nb: integer;\nc: array [2] integer = {1, 2};\n");
    CHECK(scanned.symbol("a").isInitialized);
    CHECK_FALSE(scanned.symbol("b").isInitialized);
    CHECK(scanned.symbol("c").isInitialized);
    CHECK_EQ(typeName(*scanned.symbol("c").type), "array [2] integer");
}

TEST_CASE("declaration scan", "declarations are linked to their symbols") {
    auto scanned = scan("x: integer;\nf: function void ();\nf: function void () = { }\n");
    const auto& declarations = scanned.parsed.program->declarations;
    CHECK(scanned.table->symbolFor(*declarations[0]) == &scanned.symbol("x"));
    CHECK(scanned.table->symbolFor(*declarations[1]) == &scanned.symbol("f"));
    CHECK(scanned.table->symbolFor(*declarations[2]) == &scanned.symbol("f"));
}

TEST_CASE("declaration scan", "errors are semantic errors that point at the name") {
    auto scanned = scan("total: integer;\ntotal: integer;\n");
    REQUIRE_EQ(scanned.semantic.count(), std::size_t{1});
    const Diagnostic& diagnostic = scanned.semantic.diagnostics()[0];
    CHECK(diagnostic.kind == DiagnosticKind::SemanticError);
    CHECK_EQ(diagnostic.length, std::size_t{5});
    CHECK_EQ(diagnostic.location.lineColumn(), "2:1");
}

TEST_CASE("declaration scan", "local declarations are left for the resolution pass") {
    auto scanned = scan("main: function void () = { x: integer; f: function void (); }\n");
    CHECK_EQ(globalNames(scanned), std::vector<std::string>{"function main : () -> void"});
}

TEST_CASE("declaration scan", "a broken declaration gets the error type") {
    Program program{SourceLocation{}};
    program.declarations.push_back(std::make_unique<VarDecl>(SourceLocation{}, "lost"));
    SymbolTable table;
    DiagnosticEngine diagnostics;
    DeclarationScanner(table, diagnostics).scan(program);
    REQUIRE(table.global().find("lost") != nullptr);
    CHECK(table.global().find("lost")->type->isError());
}
