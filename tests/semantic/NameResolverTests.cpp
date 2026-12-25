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

std::vector<std::string> referencesOf(const Symbol& symbol) {
    std::vector<std::string> places;
    for (const SourceLocation& reference : symbol.references) {
        places.push_back(reference.lineColumn());
    }
    return places;
}

struct IdentifierCollector : RecursiveAstVisitor {
    std::vector<Identifier*> found;
    void visitIdentifier(Identifier& node) override { found.push_back(&node); }
};

std::vector<Identifier*> identifiersIn(Resolved& resolved) {
    IdentifierCollector collector;
    resolved.parsed.program->accept(collector);
    return collector.found;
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

TEST_CASE("name resolution", "a function can be called before its definition as in figure 2") {
    auto resolved = resolve("main: function integer () = {\n"
                            "    return sum(1, 2);\n"
                            "}\n"
                            "sum: function integer (a: integer, b: integer) = {\n"
                            "    return a + b;\n"
                            "}\n");
    CHECK(resolved.semantic.count() == 0);
    const Symbol* sum = resolved.table->global().find("sum");
    REQUIRE(sum != nullptr);
    CHECK_EQ(referencesOf(*sum), std::vector<std::string>{"2:12"});
}

TEST_CASE("name resolution", "every use is linked to its symbol") {
    auto resolved = resolve("g: integer = 1;\n"
                            "f: function integer (n: integer) = {\n"
                            "    x: integer = n + g;\n"
                            "    return f(x);\n"
                            "}\n");
    CHECK(resolved.semantic.count() == 0);
    std::vector<std::string> links;
    for (Identifier* use : identifiersIn(resolved)) {
        const Symbol* symbol = resolved.table->symbolFor(*use);
        REQUIRE(symbol != nullptr);
        links.push_back(use->name + " " + use->location.lineColumn() + " -> " +
                        std::string(symbolKindName(symbol->kind)) + " at " + symbol->location.lineColumn());
    }
    CHECK_EQ(links, (std::vector<std::string>{"n 3:18 -> parameter at 2:22", "g 3:22 -> variable at 1:1",
                                              "f 4:12 -> function at 2:1", "x 4:14 -> variable at 3:5"}));
    CHECK_EQ(referencesOf(*resolved.table->global().find("g")), std::vector<std::string>{"3:22"});
}

TEST_CASE("name resolution", "an undeclared name is an error") {
    auto resolved = resolve("main: function void () = {\n"
                            "    total = 3;\n"
                            "    print missing(total);\n"
                            "}\n");
    CHECK_EQ(resolved.messages(), (std::vector<std::string>{"2:5 undefined-symbol 'total' is not declared",
                                                            "3:11 undefined-symbol function 'missing' is not declared"}));
    REQUIRE_EQ(resolved.semantic.count(), std::size_t{2});
    CHECK(resolved.semantic.diagnostics()[0].kind == DiagnosticKind::SemanticError);
    CHECK_EQ(resolved.semantic.diagnostics()[0].length, std::size_t{5});
}

TEST_CASE("name resolution", "each undeclared name is reported once per function") {
    auto resolved = resolve("f: function void () = {\n"
                            "    y = 1;\n"
                            "    y = y + 1;\n"
                            "}\n"
                            "g: function void () = {\n"
                            "    y = 2;\n"
                            "}\n");
    CHECK_EQ(resolved.messages(), (std::vector<std::string>{"2:5 undefined-symbol 'y' is not declared",
                                                            "6:5 undefined-symbol 'y' is not declared"}));
}

TEST_CASE("name resolution", "a global variable cannot be used before its declaration") {
    auto resolved = resolve("main: function integer () = {\n"
                            "    return limit;\n"
                            "}\n"
                            "limit: integer = 10;\n"
                            "after: function integer () = {\n"
                            "    return limit;\n"
                            "}\n");
    CHECK_EQ(resolved.messages(), std::vector<std::string>{
                                      "2:12 undefined-symbol 'limit' is used before its declaration at 4:1"});
    CHECK_EQ(referencesOf(*resolved.table->global().find("limit")), std::vector<std::string>{"6:12"});
}

TEST_CASE("name resolution", "global initializers follow the same order") {
    auto resolved = resolve("a: integer = b;\nb: integer = 2;\nc: integer = b;\n");
    CHECK_EQ(resolved.messages(),
             std::vector<std::string>{"1:14 undefined-symbol 'b' is used before its declaration at 2:1"});
}

TEST_CASE("name resolution", "a local is not visible before its declaration or after its block") {
    auto resolved = resolve("main: function void () = {\n"
                            "    early = 1;\n"
                            "    early: integer;\n"
                            "    { inner: integer = 1; }\n"
                            "    inner = 2;\n"
                            "}\n");
    CHECK_EQ(resolved.messages(), (std::vector<std::string>{"2:5 undefined-symbol 'early' is not declared",
                                                            "5:5 undefined-symbol 'inner' is not declared"}));
}

TEST_CASE("name resolution", "an initializer is resolved before its variable is declared") {
    auto alone = resolve("main: function void () = { x: integer = x + 1; }\n");
    CHECK_EQ(alone.messages(), std::vector<std::string>{"1:41 undefined-symbol 'x' is not declared"});

    auto outer = resolve("x: integer = 5;\nmain: function void () = { x: integer = x + 1; }\n");
    const Symbol* global = outer.table->global().find("x");
    CHECK_EQ(referencesOf(*global), std::vector<std::string>{"2:41"});
}

TEST_CASE("name resolution", "shadowing gives a warning that names the hidden symbol") {
    auto resolved = resolve("count: integer = 0;\n"
                            "helper: function void () = { }\n"
                            "main: function void (count: integer) = {\n"
                            "    helper: integer = 1;\n"
                            "    if (true) {\n"
                            "        helper: char = 'a';\n"
                            "    }\n"
                            "}\n");
    CHECK_EQ(resolved.messages(),
             (std::vector<std::string>{"3:22 shadowed-symbol 'count' hides the global variable declared at 1:1",
                                       "4:5 shadowed-symbol 'helper' hides the function declared at 2:1",
                                       "6:9 shadowed-symbol 'helper' hides the variable declared at 4:5"}));
    for (const Diagnostic& diagnostic : resolved.semantic.diagnostics()) {
        CHECK(diagnostic.kind == DiagnosticKind::SemanticWarning);
    }
    CHECK_FALSE(resolved.semantic.hasErrors());
}

TEST_CASE("name resolution", "the inner symbol wins while it is in scope") {
    auto resolved = resolve("x: integer = 1;\n"
                            "main: function void () = {\n"
                            "    { x: boolean = true; print x; }\n"
                            "    print x;\n"
                            "}\n");
    const Symbol* global = resolved.table->global().find("x");
    const Scope& inner = *resolved.table->global().children[0]->children[0];
    CHECK_EQ(referencesOf(*inner.find("x")), std::vector<std::string>{"3:32"});
    CHECK_EQ(referencesOf(*global), std::vector<std::string>{"4:11"});
}

TEST_CASE("name resolution", "a global declared later is not shadowed") {
    auto resolved = resolve("main: function void () = { late: integer; }\nlate: integer;\n");
    CHECK(resolved.semantic.count() == 0);
}

TEST_CASE("name resolution", "names inside array sizes and branches and loops are resolved") {
    auto resolved = resolve("main: function void () = {\n"
                            "    a: array [n] integer;\n"
                            "    for (i = 0; i < 3; i++) print j;\n"
                            "    if (k) print 1; else print m;\n"
                            "}\n");
    CHECK_EQ(resolved.messages(), (std::vector<std::string>{"2:15 undefined-symbol 'n' is not declared",
                                                            "3:10 undefined-symbol 'i' is not declared",
                                                            "3:35 undefined-symbol 'j' is not declared",
                                                            "4:9 undefined-symbol 'k' is not declared",
                                                            "4:32 undefined-symbol 'm' is not declared"}));
}

TEST_CASE("name resolution", "a local is not visible inside its own initializer") {
    std::string text = "x: integer = 1;\n"
                       "main: function void () = {\n"
                       "    x: boolean = x > 0;\n"
                       "    print x;\n"
                       "}\n";
    auto resolved = resolve(text);
    auto typeAt = [&](std::size_t offset) {
        for (const Symbol* symbol : resolved.table->visibleAt(offset)) {
            if (symbol->name == "x") {
                return typeName(*symbol->type);
            }
        }
        return std::string("none");
    };
    CHECK_EQ(typeAt(text.find("x > 0") + 1), "integer");
    CHECK_EQ(typeAt(text.find("print x")), "boolean");
}

TEST_CASE("name resolution", "a local prototype is visible only below its line") {
    std::string text = "main: function void () = {\n"
                       "    print 1;\n"
                       "    helper: function integer ();\n"
                       "    print 2;\n"
                       "}\n";
    auto resolved = resolve(text);
    CHECK_EQ(resolved.table->visibleAt(text.find("print 1")).size(), std::size_t{1});
    CHECK_EQ(resolved.table->visibleAt(text.find("print 2")).size(), std::size_t{2});
}

TEST_CASE("name resolution", "a local prototype must match the function it names") {
    const std::string definition = "g: function boolean (n: integer) = { return n > 0; }\n";
    auto wrong = resolve("main: function void () = {\n    g: function integer (n: string);\n}\n" + definition);
    CHECK_EQ(wrong.messages(),
             std::vector<std::string>{"2:5 conflicting-declaration function 'g' is declared here as "
                                      "(string) -> integer but as (integer) -> boolean at 4:1"});
    auto right = resolve("main: function void () = {\n    g: function boolean (n: integer);\n}\n" + definition);
    CHECK_EQ(right.messages(),
             std::vector<std::string>{"2:5 shadowed-symbol 'g' hides the function declared at 4:1"});
    auto variable = resolve("g: integer = 1;\nmain: function void () = {\n    g: function boolean ();\n}\n");
    CHECK_EQ(variable.messages(),
             std::vector<std::string>{"3:5 shadowed-symbol 'g' hides the global variable declared at 1:1"});
}

TEST_CASE("name resolution", "a local prototype is compared with a prototype of an outer block too") {
    auto resolved = resolve("main: function void () = {\n"
                            "    g: function integer ();\n"
                            "    { g: function char (); }\n"
                            "}\n");
    CHECK_EQ(resolved.messages(),
             std::vector<std::string>{"3:7 conflicting-declaration function 'g' is declared here as () -> char "
                                      "but as () -> integer at 2:5"});
}
