#include "framework/TestFramework.hpp"
#include "intellisense/Hover.hpp"
#include "semantic/Analyzer.hpp"
#include "support/ParseHelpers.hpp"

using namespace bminor;

namespace {

std::string hover(std::string text) {
    std::size_t cursor = text.find('|');
    text.erase(cursor, 1);
    auto parsed = bmtest::parseText(text);
    auto table = analyzeProgram(*parsed.program, parsed.diagnostics);
    HoverResult result = hoverAt(parsed.tokens, *parsed.program, *table, cursor);
    if (result.symbol == nullptr) {
        return result.name + "?";
    }
    const Symbol& symbol = *result.symbol;
    return std::string(symbolKindName(symbol.kind)) + " " + symbol.name + " " + typeName(*symbol.type) + " " +
           symbol.location.lineColumn();
}

std::string signature(std::string text) {
    std::size_t cursor = text.find('|');
    text.erase(cursor, 1);
    auto parsed = bmtest::parseText(text);
    auto table = analyzeProgram(*parsed.program, parsed.diagnostics);
    HoverResult result = hoverAt(parsed.tokens, *parsed.program, *table, cursor);
    return result.symbol != nullptr ? signatureOf(*result.symbol) : "nothing";
}

}

TEST_CASE("hover", "a use shows the symbol it refers to") {
    CHECK_EQ(hover("n: integer = 1;\nf: function integer () = { return |n; }\n"), "variable n integer 1:1");
    CHECK_EQ(hover("f: function integer (n: integer) = { return |n; }\n"), "parameter n integer 1:22");
    CHECK_EQ(hover("f: function integer () = { return |f(); }\n"), "function f () -> integer 1:1");
}

TEST_CASE("hover", "a declaration shows its own symbol") {
    CHECK_EQ(hover("|n: integer = 1;\n"), "variable n integer 1:1");
    CHECK_EQ(hover("|f: function void (a: array [] char) = { }\n"), "function f (array [] char) -> void 1:1");
    CHECK_EQ(hover("f: function void (|a: array [] char) = { }\n"), "parameter a array [] char 1:19");
    CHECK_EQ(hover("f: function void () = {\n  |x: string;\n}\n"), "variable x string 2:3");
}

TEST_CASE("hover", "every place inside the word and right after it counts") {
    CHECK_EQ(hover("cou|nt: integer;\n"), "variable count integer 1:1");
    CHECK_EQ(hover("count|: integer;\n"), "variable count integer 1:1");
    CHECK_EQ(hover("count:| integer;\n"), "?");
}

TEST_CASE("hover", "the same name in different scopes gives different symbols") {
    const std::string start = "x: integer = 1;\nf: function void () = {\n";
    CHECK_EQ(hover(start + "print |x;\nx: string = \"a\";\n{ x: char = 'c'; print x; }\nprint x;\n}\n"),
             "variable x integer 1:1");
    CHECK_EQ(hover(start + "print x;\nx: string = \"a\";\n{ x: char = 'c'; print |x; }\nprint x;\n}\n"),
             "variable x char 5:3");
    CHECK_EQ(hover(start + "print x;\nx: string = \"a\";\n{ x: char = 'c'; print x; }\nprint |x;\n}\n"),
             "variable x string 4:1");
}

TEST_CASE("hover", "an initializer refers to the outer variable") {
    CHECK_EQ(hover("x: integer = 1;\nf: function void () = {\nx: integer = |x + 1;\n}\n"), "variable x integer 1:1");
    CHECK_EQ(hover("x: integer = 1;\nf: function void () = {\n|x: integer = x + 1;\n}\n"), "variable x integer 3:1");
}

TEST_CASE("hover", "every prototype shows the function it belongs to") {
    const std::string body = "f: function void (n: integer) = { }\n";
    CHECK_EQ(hover("|f: function void (n: integer);\n" + body), "function f (integer) -> void 2:1");
    CHECK_EQ(hover(body + "f: function void (n: integer);\n|f: function void (n: integer);\n"),
             "function f (integer) -> void 1:1");
    CHECK_EQ(hover("|f: function void (n: integer);\n"), "function f (integer) -> void 1:1");
}

TEST_CASE("hover", "a name without a symbol") {
    CHECK_EQ(hover("f: function void () = { print |lost; }\n"), "lost?");
    CHECK_EQ(hover("f: function void () = { print |late; }\nlate: integer = 1;\n"), "late?");
    CHECK_EQ(hover("f: function void (|n: integer);\n"), "n?");
    CHECK_EQ(hover("x: integer = 1;\n|x: boolean = true;\n"), "x?");
    CHECK_EQ(hover("f: function void ();\n|f: function integer () = { return 1; }\n"), "f?");
}

TEST_CASE("hover", "places that are not a name") {
    CHECK_EQ(hover("n: inte|ger = 1;\n"), "?");
    CHECK_EQ(hover("n: integer = 1|0;\n"), "?");
    CHECK_EQ(hover("n: integer = 1;\n/* n| */\n"), "?");
    CHECK_EQ(hover("s: string = \"n|\";\nn: integer;\n"), "?");
    CHECK_EQ(hover("|"), "?");
}

TEST_CASE("hover", "names inside every kind of statement and expression") {
    const std::string start = "n: integer = 1;\na: array [2] integer = {1, 2};\ng: function integer (k: integer) = "
                              "{ return k; }\nf: function integer () = {\n";
    const std::string expected = "variable n integer 1:1";
    for (const char* statement :
         {"if (|n == 1) { }", "if (true) print |n;", "if (true) { } else print |n;", "for (|n = 0; n < 2; n++) { }",
          "for (n = 0; |n < 2; n++) { }", "for (n = 0; n < 2; |n++) { }", "for (n = 0; n < 2; n++) print |n;",
          "print 1, |n;", "return -|n;", "a[|n] = 2;", "a[0] = |n;", "g(g(|n));", "x: integer = (|n);"}) {
        CHECK_EQ(hover(start + statement + "\n}\n"), expected);
    }
}

TEST_CASE("hover", "a program with an error somewhere else") {
    CHECK_EQ(hover("n: integer = 1;\nf: function void () = {\nif (\nprint |n;\n}\n"), "variable n integer 1:1");
    CHECK_EQ(hover("n: integer = 1;\nf: function void () = {\nx: integer = \"a\";\nprint |x;\n"),
             "variable x integer 3:1");
}

TEST_CASE("hover", "the signature has the names of the parameters") {
    CHECK_EQ(signature("add: function integer (a: integer, b: array [] char) = { return |add(1, b); }\n"),
             "add: function integer (a: integer, b: array [] char)");
    CHECK_EQ(signature("|run: function void ();\n"), "run: function void ()");
    CHECK_EQ(signature("|n: integer = 1;\n"), "");
    CHECK_EQ(signature("f: function void (old: integer);\n|f: function void (new: integer) = { }\n"),
             "f: function void (new: integer)");
}

TEST_CASE("hover", "a variable with a broken value") {
    CHECK_EQ(hover("f: function void () = {\nx: integer = ;\nprint |x;\n}\n"), "variable x integer 2:1");
    CHECK_EQ(signature("f: function integer (a: integer);\n|f: function integer (a: , b: char) = { }\n"),
             "f: function integer (a: <error>, b: <error>)");
}
