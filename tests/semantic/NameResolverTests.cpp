#include "framework/TestFramework.hpp"
#include "semantic/DeclarationScanner.hpp"
#include "semantic/NameResolver.hpp"
#include "support/ParseHelpers.hpp"

#include <memory>

using namespace bminor;

namespace {

struct Resolved {
    bmtest::ParseResult parsed;
    std::unique_ptr<SymbolTable> table = std::make_unique<SymbolTable>();
    DiagnosticEngine semantic;

    std::vector<std::string> messages() const {
        std::vector<std::string> result;
        for (const Diagnostic& diagnostic : semantic.sortedByPosition()) {
            result.push_back(diagnostic.location.lineColumn() + " " + diagnostic.code + " " + diagnostic.message);
        }
        return result;
    }
};

Resolved resolve(const std::string& text) {
    Resolved result;
    result.parsed = bmtest::parseText(text);
    DeclarationScanner(*result.table, result.semantic).scan(*result.parsed.program);
    NameResolver(*result.table, result.semantic).resolve(*result.parsed.program);
    return result;
}

void dumpScope(const Scope& scope, std::vector<std::string>& lines) {
    std::string indent(static_cast<std::size_t>(scope.level) * 2, ' ');
    lines.push_back(indent + std::string(scopeKindName(scope.kind)) + (scope.label.empty() ? "" : " [" + scope.label + "]"));
    for (const auto& symbol : scope.symbols) {
        lines.push_back(indent + "  " + std::string(symbolKindName(symbol->kind)) + " " + symbol->name + " : " +
                        typeName(*symbol->type) + " at " + symbol->location.lineColumn());
    }
    for (const auto& child : scope.children) {
        dumpScope(*child, lines);
    }
}

std::vector<std::string> scopeTree(const Resolved& resolved) {
    std::vector<std::string> lines;
    dumpScope(resolved.table->global(), lines);
    return lines;
}

}

TEST_CASE("name resolution", "the scopes of figure 1 in the spec") {
    auto resolved = resolve("factorial: function integer (n: integer) = {\n"
                            "    if (n <= 1) { return 1; }\n"
                            "    return n * factorial(n - 1);\n"
                            "}\n");
    CHECK(resolved.semantic.count() == 0);
    CHECK_EQ(scopeTree(resolved), (std::vector<std::string>{"Global Scope",
                                                            "  function factorial : (integer) -> integer at 1:1",
                                                            "  Function Scope [factorial]",
                                                            "    parameter n : integer at 1:30",
                                                            "    Block Scope [if-true branch]"}));
}

TEST_CASE("name resolution", "parameters and locals share the function scope") {
    auto resolved = resolve("f: function void (a: integer, b: array [] char) = {\n"
                            "    total: integer = 0;\n"
                            "    flag: boolean;\n"
                            "}\n");
    CHECK(resolved.semantic.count() == 0);
    CHECK_EQ(scopeTree(resolved), (std::vector<std::string>{"Global Scope",
                                                            "  function f : (integer, array [] char) -> void at 1:1",
                                                            "  Function Scope [f]",
                                                            "    parameter a : integer at 1:19",
                                                            "    parameter b : array [] char at 1:31",
                                                            "    variable total : integer at 2:5",
                                                            "    variable flag : boolean at 3:5"}));
}

TEST_CASE("name resolution", "branches and loops and inner blocks open block scopes") {
    auto resolved = resolve("main: function void () = {\n"
                            "    if (true) { a: integer; } else { b: integer; }\n"
                            "    for (;;) { c: char; }\n"
                            "    { d: string; }\n"
                            "    if (false) print 1;\n"
                            "}\n");
    CHECK(resolved.semantic.count() == 0);
    CHECK_EQ(scopeTree(resolved), (std::vector<std::string>{"Global Scope",
                                                            "  function main : () -> void at 1:1",
                                                            "  Function Scope [main]",
                                                            "    Block Scope [if-true branch]",
                                                            "      variable a : integer at 2:17",
                                                            "    Block Scope [else branch]",
                                                            "      variable b : integer at 2:38",
                                                            "    Block Scope [for body]",
                                                            "      variable c : char at 3:16",
                                                            "    Block Scope [block]",
                                                            "      variable d : string at 4:7",
                                                            "    Block Scope [if-true branch]"}));
}

TEST_CASE("name resolution", "prototypes and globals do not open scopes") {
    auto resolved = resolve("g: integer = 1;\nf: function integer (x: integer);\n");
    CHECK(resolved.table->global().children.empty());
    CHECK_EQ(resolved.table->global().symbols.size(), std::size_t{2});
}

TEST_CASE("name resolution", "a local declared twice in one scope") {
    auto resolved = resolve("main: function void () = {\n"
                            "    x: integer;\n"
                            "    x: char;\n"
                            "}\n");
    CHECK_EQ(resolved.messages(),
             std::vector<std::string>{"3:5 duplicate-declaration 'x' is already declared as a variable at 2:5"});
}

TEST_CASE("name resolution", "a local cannot reuse the name of a parameter") {
    auto resolved = resolve("f: function void (n: integer) = {\n"
                            "    n: integer = 2;\n"
                            "}\n");
    CHECK_EQ(resolved.messages(),
             std::vector<std::string>{"2:5 duplicate-declaration 'n' is already declared as a parameter at 1:19"});
}

TEST_CASE("name resolution", "two parameters with the same name") {
    auto resolved = resolve("f: function void (a: integer, a: char) = { }\n");
    CHECK_EQ(resolved.messages(),
             std::vector<std::string>{"1:31 duplicate-declaration 'a' is already declared as a parameter at 1:19"});
}

TEST_CASE("name resolution", "the same name in sibling blocks is fine") {
    auto resolved = resolve("main: function void () = {\n"
                            "    { x: integer; }\n"
                            "    { x: boolean; }\n"
                            "}\n");
    CHECK(resolved.semantic.count() == 0);
}

TEST_CASE("name resolution", "a local prototype is declared in its block") {
    auto resolved = resolve("main: function void () = {\n"
                            "    helper: function integer (x: integer);\n"
                            "}\n");
    CHECK(resolved.semantic.count() == 0);
    const Scope& body = *resolved.table->global().children[0];
    const Symbol* helper = body.find("helper");
    REQUIRE(helper != nullptr);
    CHECK(helper->isPrototypeOnly());
    CHECK(resolved.table->global().find("helper") == nullptr);
}

TEST_CASE("name resolution", "scope ranges cover the braces") {
    std::string text = "main: function void () = {\n"
                       "    if (true) { x: integer; }\n"
                       "}\n";
    auto resolved = resolve(text);
    std::size_t open = text.find('{');
    std::size_t close = text.rfind('}');
    std::size_t inner = text.find("x:");
    CHECK_EQ(resolved.table->innermostScopeAt(open).label, "main");
    CHECK_EQ(resolved.table->innermostScopeAt(close).label, "main");
    CHECK_EQ(resolved.table->innermostScopeAt(close + 1).kind, ScopeKind::Global);
    CHECK_EQ(resolved.table->innermostScopeAt(inner).label, "if-true branch");
    CHECK_EQ(resolved.table->innermostScopeAt(open - 1).kind, ScopeKind::Global);
}

TEST_CASE("name resolution", "an unclosed body reaches the end of the file") {
    std::string text = "main: function void () = {\n    x: integer;\n    ";
    auto resolved = resolve(text);
    CHECK_EQ(resolved.table->innermostScopeAt(text.size()).label, "main");
}

TEST_CASE("name resolution", "local declarations are linked to their symbols") {
    auto resolved = resolve("f: function void (p: integer) = { q: integer; }\n");
    auto& function = dynamic_cast<FuncDecl&>(*resolved.parsed.program->declarations[0]);
    const Scope& body = *resolved.table->global().children[0];
    CHECK(resolved.table->symbolFor(*function.params[0]) == body.find("p"));
    auto& statement = dynamic_cast<DeclStmt&>(*function.body->statements[0]);
    CHECK(resolved.table->symbolFor(*statement.declaration) == body.find("q"));
    CHECK(body.find("p")->isInitialized);
    CHECK_FALSE(body.find("q")->isInitialized);
}

TEST_CASE("name resolution", "a tree with syntax errors does not crash the resolver") {
    auto resolved = resolve("f: function void () = {\n"
                            "    if ( ) { x: integer; }\n"
                            "    for (; ;\n"
                            "    y: integer = ;\n"
                            "    { z: \n");
    CHECK(resolved.parsed.diagnostics.hasErrors());
    CHECK_FALSE(resolved.table->global().children.empty());
}
