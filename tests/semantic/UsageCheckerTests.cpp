#include "framework/TestFramework.hpp"
#include "semantic/DeclarationScanner.hpp"
#include "semantic/NameResolver.hpp"
#include "semantic/UsageChecker.hpp"
#include "support/ParseHelpers.hpp"

#include <memory>

using namespace bminor;

namespace {

struct Checked {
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

    const Symbol& local(const std::string& name) const {
        const Symbol* found = table->global().children.at(0)->find(name);
        if (found == nullptr) {
            throw std::runtime_error("no local named " + name);
        }
        return *found;
    }
};

Checked check(const std::string& text) {
    Checked result;
    result.parsed = bmtest::parseText(text);
    DeclarationScanner(*result.table, result.semantic).scan(*result.parsed.program);
    NameResolver(*result.table, result.semantic).resolve(*result.parsed.program);
    UsageChecker(*result.table, result.semantic)
        .check(*result.parsed.program, !result.parsed.diagnostics.hasErrors());
    return result;
}

}

TEST_CASE("usage", "a program that reads everything gives no messages") {
    auto checked = check("limit: integer = 3;\n"
                         "main: function integer (n: integer) = {\n"
                         "    total: integer = 0;\n"
                         "    i: integer;\n"
                         "    for (i = 0; i < limit; i++) { total = total + n; }\n"
                         "    return total;\n"
                         "}\n");
    CHECK_EQ(checked.messages(), std::vector<std::string>{});
    CHECK(checked.local("i").isInitialized);
    CHECK(checked.local("i").isUsed);
}

TEST_CASE("usage", "reading a local before it gets a value") {
    auto checked = check("main: function integer () = {\n"
                         "    x: integer;\n"
                         "    print x;\n"
                         "    print x;\n"
                         "    x = 5;\n"
                         "    return x;\n"
                         "}\n");
    CHECK_EQ(checked.messages(),
             std::vector<std::string>{"3:11 uninitialized-variable 'x' is read before it is given a value"});
    CHECK_FALSE(checked.local("x").isInitialized);
    CHECK(checked.semantic.diagnostics()[0].kind == DiagnosticKind::SemanticWarning);
    CHECK_FALSE(checked.semantic.hasErrors());
}

TEST_CASE("usage", "the right side of an assignment is read first") {
    auto checked = check("main: function integer () = {\n"
                         "    count: integer;\n"
                         "    count = count + 1;\n"
                         "    return count;\n"
                         "}\n");
    CHECK_EQ(checked.messages(),
             std::vector<std::string>{"3:13 uninitialized-variable 'count' is read before it is given a value"});
}

TEST_CASE("usage", "an increment reads its variable") {
    auto checked = check("main: function void () = {\n"
                         "    n: integer;\n"
                         "    n++;\n"
                         "}\n");
    CHECK_EQ(checked.messages(),
             std::vector<std::string>{"3:5 uninitialized-variable 'n' is read before it is given a value"});
}

TEST_CASE("usage", "parameters and globals and arrays always have a value") {
    auto checked = check("g: integer;\n"
                         "f: function integer (p: integer) = {\n"
                         "    a: array [3] integer;\n"
                         "    return p + g + a[0];\n"
                         "}\n");
    CHECK_EQ(checked.messages(), std::vector<std::string>{});
}

TEST_CASE("usage", "the check follows source order") {
    auto checked = check("main: function void (flag: boolean) = {\n"
                         "    x: integer;\n"
                         "    if (flag) { x = 1; }\n"
                         "    print x;\n"
                         "}\n");
    CHECK_EQ(checked.messages(), std::vector<std::string>{});
}

TEST_CASE("usage", "variables that are never read") {
    auto checked = check("unused: integer = 1;\n"
                         "main: function void (p: integer) = {\n"
                         "    a: integer = 2;\n"
                         "    b: integer;\n"
                         "    b = 3;\n"
                         "    c: array [2] integer;\n"
                         "    c[0] = 1;\n"
                         "}\n");
    CHECK_EQ(checked.messages(),
             (std::vector<std::string>{"1:1 unused-variable 'unused' is declared but never read",
                                       "3:5 unused-variable 'a' is declared but never read",
                                       "4:5 unused-variable 'b' is declared but never read",
                                       "6:5 unused-variable 'c' is declared but never read"}));
    for (const Diagnostic& diagnostic : checked.semantic.diagnostics()) {
        CHECK(diagnostic.kind == DiagnosticKind::SemanticInfo);
    }
    CHECK(checked.local("b").isInitialized);
    CHECK_FALSE(checked.local("b").isUsed);
}

TEST_CASE("usage", "parameters and functions are not reported as unused") {
    auto checked = check("helper: function void (x: integer) = { }\n"
                         "main: function void () = { }\n");
    CHECK_EQ(checked.messages(), std::vector<std::string>{});
}

TEST_CASE("usage", "reads in initializers and indexes and calls count") {
    auto checked = check("size: integer = 2;\n"
                         "copy: integer = size;\n"
                         "f: function integer (x: integer) = { return x; }\n"
                         "main: function integer () = {\n"
                         "    i: integer = 0;\n"
                         "    a: array [2] integer = {1, 2};\n"
                         "    a[i] = f(copy);\n"
                         "    return a[1];\n"
                         "}\n");
    CHECK_EQ(checked.messages(), std::vector<std::string>{});
    CHECK(checked.table->global().find("f")->isUsed);
    CHECK_FALSE(checked.table->global().find("main")->isUsed);
}

TEST_CASE("usage", "a hidden variable keeps its own flags") {
    auto checked = check("x: integer = 1;\n"
                         "main: function void () = {\n"
                         "    x: integer;\n"
                         "    x = 2;\n"
                         "}\n");
    CHECK_EQ(checked.messages(),
             (std::vector<std::string>{"1:1 unused-variable 'x' is declared but never read",
                                       "3:5 shadowed-symbol 'x' hides the global variable declared at 1:1",
                                       "3:5 unused-variable 'x' is declared but never read"}));
}

TEST_CASE("usage", "undefined names are skipped") {
    auto checked = check("main: function integer () = {\n"
                         "    y = z;\n"
                         "    return 0;\n"
                         "}\n");
    CHECK_EQ(checked.messages(), (std::vector<std::string>{"2:5 undefined-symbol 'y' is not declared",
                                                           "2:9 undefined-symbol 'z' is not declared"}));
}

TEST_CASE("usage", "a tree with syntax errors gets flags but no usage messages") {
    auto checked = check("main: function void () = {\n"
                         "    x: integer;\n"
                         "    print x;\n"
                         "    w: integer = ;\n"
                         "    for (;;\n");
    CHECK(checked.parsed.diagnostics.hasErrors());
    CHECK_EQ(checked.messages(), std::vector<std::string>{});
    CHECK(checked.local("x").isUsed);
    CHECK_FALSE(checked.local("x").isInitialized);
}

TEST_CASE("usage", "the step of a loop runs after its body") {
    auto good = check("main: function void () = {\n"
                      "    i: integer;\n"
                      "    s: integer;\n"
                      "    for (i = 0; i < 9; i = i + s) { s = 1; }\n"
                      "}\n");
    CHECK_EQ(good.messages(), std::vector<std::string>{});
    CHECK(good.local("s").isInitialized);
    auto bad = check("main: function void () = {\n"
                     "    i: integer;\n"
                     "    s: integer;\n"
                     "    for (i = s; i < 9; i++) { s = 1; }\n"
                     "}\n");
    CHECK_EQ(bad.messages(),
             std::vector<std::string>{"4:14 uninitialized-variable 's' is read before it is given a value"});
}

TEST_CASE("usage", "a global that is used too early is not reported as never read") {
    auto checked = check("f: function integer () = { return late; }\n"
                         "late: integer = 1;\n");
    CHECK_EQ(checked.messages(),
             std::vector<std::string>{"1:35 undefined-symbol 'late' is used before its declaration at 2:1"});
}
