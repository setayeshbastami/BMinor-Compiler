#include "ast/Ast.hpp"
#include "framework/TestFramework.hpp"
#include "semantic/SymbolTable.hpp"

#include <algorithm>

using namespace bminor;

namespace {

Symbol makeSymbol(std::string name, SymbolKind kind, TypeRef type, std::size_t offset) {
    Symbol symbol;
    symbol.name = std::move(name);
    symbol.kind = kind;
    symbol.type = std::move(type);
    symbol.location.offset = offset;
    return symbol;
}

std::vector<std::string> namesOf(const std::vector<const Symbol*>& symbols) {
    std::vector<std::string> names;
    for (const Symbol* symbol : symbols) {
        names.push_back(symbol->name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

}

TEST_CASE("symbol table", "a new table starts in the global scope") {
    SymbolTable table;
    CHECK_EQ(table.level(), 0);
    CHECK(&table.current() == &table.global());
    CHECK(table.global().kind == ScopeKind::Global);
    CHECK(table.global().parent == nullptr);
    CHECK(table.global().contains(0));
    CHECK(table.global().contains(1000000));
}

TEST_CASE("symbol table", "bind and look up in one scope") {
    SymbolTable table;
    Symbol& x = table.bind(makeSymbol("x", SymbolKind::Variable, integerType(), 0));
    CHECK(table.lookup("x") == &x);
    CHECK(table.lookupCurrent("x") == &x);
    CHECK(table.lookup("y") == nullptr);
    CHECK(x.scope == &table.global());
    CHECK(x.isGlobal());
}

TEST_CASE("symbol table", "entering and leaving scopes changes the level") {
    SymbolTable table;
    table.bind(makeSymbol("g", SymbolKind::Variable, integerType(), 0));
    Scope& body = table.enterScope(ScopeKind::Function, "main body", 10);
    CHECK_EQ(table.level(), 1);
    CHECK(body.parent == &table.global());
    table.enterScope(ScopeKind::Block, "if-true branch", 20);
    CHECK_EQ(table.level(), 2);
    Symbol& inner = table.bind(makeSymbol("t", SymbolKind::Variable, charType(), 25));
    CHECK_FALSE(inner.isGlobal());
    CHECK(table.lookup("g") != nullptr);
    CHECK(table.lookupCurrent("g") == nullptr);
    table.exitScope(40);
    CHECK_EQ(table.level(), 1);
    CHECK(table.lookup("t") == nullptr);
    table.exitScope(50);
    CHECK_EQ(table.level(), 0);
}

TEST_CASE("symbol table", "inner declarations hide outer ones") {
    SymbolTable table;
    Symbol& outer = table.bind(makeSymbol("x", SymbolKind::Variable, integerType(), 0));
    table.enterScope(ScopeKind::Function, "main body", 10);
    Symbol& inner = table.bind(makeSymbol("x", SymbolKind::Variable, booleanType(), 12));
    CHECK(table.lookup("x") == &inner);
    table.exitScope(30);
    CHECK(table.lookup("x") == &outer);
}

TEST_CASE("symbol table", "leaving the global scope does nothing") {
    SymbolTable table;
    table.exitScope(5);
    CHECK_EQ(table.level(), 0);
    CHECK(&table.current() == &table.global());
}

TEST_CASE("symbol table", "scopes form a tree with labels and ranges") {
    SymbolTable table;
    table.enterScope(ScopeKind::Function, "factorial body", 30);
    table.enterScope(ScopeKind::Block, "if-true branch", 50);
    table.exitScope(70);
    table.enterScope(ScopeKind::Block, "else branch", 80);
    table.exitScope(90);
    table.exitScope(100);
    REQUIRE_EQ(table.global().children.size(), std::size_t{1});
    const Scope& body = *table.global().children[0];
    CHECK_EQ(body.label, "factorial body");
    CHECK_EQ(body.startOffset, std::size_t{30});
    CHECK_EQ(body.endOffset, std::size_t{100});
    REQUIRE_EQ(body.children.size(), std::size_t{2});
    CHECK_EQ(body.children[0]->label, "if-true branch");
    CHECK_EQ(body.children[1]->label, "else branch");
    CHECK(body.children[1]->parent == &body);
    CHECK_EQ(body.children[1]->level, 2);
}

TEST_CASE("symbol table", "symbols keep their declaration order") {
    SymbolTable table;
    table.bind(makeSymbol("b", SymbolKind::Variable, integerType(), 0));
    table.bind(makeSymbol("a", SymbolKind::Function, functionType(voidType(), {}), 5));
    REQUIRE_EQ(table.global().symbols.size(), std::size_t{2});
    CHECK_EQ(table.global().symbols[0]->name, "b");
    CHECK_EQ(table.global().symbols[1]->name, "a");
}

TEST_CASE("symbol table", "a second symbol with the same name does not replace the first") {
    Scope scope(ScopeKind::Global, "", 0, nullptr);
    Symbol& first = scope.add(makeSymbol("x", SymbolKind::Variable, integerType(), 0));
    scope.add(makeSymbol("x", SymbolKind::Variable, charType(), 9));
    CHECK(scope.find("x") == &first);
}

TEST_CASE("symbol table", "tree nodes can be linked to symbols") {
    SymbolTable table;
    Symbol& x = table.bind(makeSymbol("x", SymbolKind::Variable, integerType(), 0));
    Identifier use(SourceLocation{}, "x");
    Identifier other(SourceLocation{}, "x");
    table.link(use, x);
    CHECK(table.symbolFor(use) == &x);
    CHECK(table.symbolFor(other) == nullptr);
}

TEST_CASE("symbol table", "the innermost scope at a position") {
    SymbolTable table;
    table.enterScope(ScopeKind::Function, "main body", 10);
    table.enterScope(ScopeKind::Block, "loop body", 20);
    table.exitScope(30);
    table.exitScope(40);
    CHECK_EQ(table.innermostScopeAt(5).kind, ScopeKind::Global);
    CHECK_EQ(table.innermostScopeAt(10).label, "main body");
    CHECK_EQ(table.innermostScopeAt(25).label, "loop body");
    CHECK_EQ(table.innermostScopeAt(30).label, "main body");
    CHECK_EQ(table.innermostScopeAt(40).kind, ScopeKind::Global);
}

TEST_CASE("symbol table", "visible symbols follow declaration order and shadowing") {
    SymbolTable table;
    table.bind(makeSymbol("total", SymbolKind::Variable, integerType(), 0));
    table.bind(makeSymbol("main", SymbolKind::Function, functionType(integerType(), {}), 20));
    table.enterScope(ScopeKind::Function, "main body", 40);
    table.bind(makeSymbol("total", SymbolKind::Variable, booleanType(), 50));
    table.bind(makeSymbol("late", SymbolKind::Variable, charType(), 90));
    table.exitScope(120);
    table.bind(makeSymbol("helper", SymbolKind::Function, functionType(voidType(), {}), 200));
    table.bind(makeSymbol("after", SymbolKind::Variable, integerType(), 250));

    CHECK_EQ(namesOf(table.visibleAt(45)), (std::vector<std::string>{"helper", "main", "total"}));
    CHECK(table.visibleAt(45).size() == 3);
    auto at60 = table.visibleAt(60);
    CHECK_EQ(namesOf(at60), (std::vector<std::string>{"helper", "main", "total"}));
    for (const Symbol* symbol : at60) {
        if (symbol->name == "total") {
            CHECK(symbol->type->kind == TypeKind::Boolean);
        }
    }
    CHECK_EQ(namesOf(table.visibleAt(100)), (std::vector<std::string>{"helper", "late", "main", "total"}));
    CHECK_EQ(namesOf(table.visibleAt(300)), (std::vector<std::string>{"after", "helper", "main", "total"}));
}

TEST_CASE("symbol table", "kind names") {
    CHECK_EQ(symbolKindName(SymbolKind::Variable), "variable");
    CHECK_EQ(symbolKindName(SymbolKind::Function), "function");
    CHECK_EQ(symbolKindName(SymbolKind::Parameter), "parameter");
    CHECK_EQ(scopeKindName(ScopeKind::Global), "Global Scope");
    CHECK_EQ(scopeKindName(ScopeKind::Function), "Function Scope");
    CHECK_EQ(scopeKindName(ScopeKind::Block), "Block Scope");
}

TEST_CASE("symbol table", "only functions without a body are prototypes") {
    Symbol function = makeSymbol("f", SymbolKind::Function, functionType(voidType(), {}), 0);
    function.isDefined = false;
    CHECK(function.isPrototypeOnly());
    function.isDefined = true;
    CHECK_FALSE(function.isPrototypeOnly());
    Symbol variable = makeSymbol("x", SymbolKind::Variable, integerType(), 0);
    CHECK_FALSE(variable.isPrototypeOnly());
}
