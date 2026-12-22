#include "framework/TestFramework.hpp"
#include "semantic/Analyzer.hpp"
#include "semantic/SymbolJson.hpp"
#include "support/ParseHelpers.hpp"

using namespace bminor;

namespace {

struct Analyzed {
    bmtest::ParseResult parsed;
    std::unique_ptr<SymbolTable> table;

    std::string symbol(const std::string& name) const {
        JsonWriter json;
        const Symbol* found = table->global().find(name);
        if (found == nullptr) {
            throw std::runtime_error("no symbol named " + name);
        }
        writeSymbol(json, *found);
        return json.text();
    }
};

Analyzed analyze(const std::string& text) {
    Analyzed result{bmtest::parseText(text), nullptr};
    result.table = analyzeProgram(*result.parsed.program, result.parsed.diagnostics);
    return result;
}

}

TEST_CASE("symbol json", "a symbol has every field of the spec") {
    std::string text = analyze("g: integer = 1;\nf: function integer () = { return g; }\n").symbol("g");
    for (const char* field : {"name", "kind", "type", "scope", "definition_loc", "references", "signature",
                              "is_initialized", "is_used"}) {
        CHECK_CONTAINS(text, "\"" + std::string(field) + "\": ");
    }
    CHECK_CONTAINS(text, "\"kind\": \"variable\"");
    CHECK_CONTAINS(text, "\"scope\": \"Global Scope\"");
    CHECK_CONTAINS(text, "\"signature\": null");
    CHECK_CONTAINS(text, "\"is_initialized\": true");
    CHECK_CONTAINS(text, "\"is_used\": true");
    CHECK_CONTAINS(text, "\"line\": 2,\n      \"column\": 35");
}

TEST_CASE("symbol json", "a function has a signature") {
    std::string text = analyze("f: function boolean (a: integer, b: array [] char) = { return true; }\n").symbol("f");
    CHECK_CONTAINS(text, "\"type\": \"(integer, array [] char) -> boolean\"");
    CHECK_CONTAINS(text, "\"parameters\": [\n      \"integer\",\n      \"array [] char\"\n    ]");
    CHECK_CONTAINS(text, "\"returns\": \"boolean\"");
    CHECK_CONTAINS(text, "\"prototype_loc\": null");
    CHECK_CONTAINS(text, "\"is_initialized\": null");
}

TEST_CASE("symbol json", "a prototype has no definition") {
    std::string text = analyze("f: function void ();\n").symbol("f");
    CHECK_CONTAINS(text, "\"definition_loc\": null");
    CHECK_CONTAINS(text, "\"prototype_loc\": {");
}

TEST_CASE("symbol json", "scopes are nested like the tree") {
    auto analyzed = analyze("main: function void () = {\n    if (true) { x: integer; }\n}\n");
    JsonWriter json;
    writeScope(json, *analyzed.table->global().children.at(0));
    CHECK_CONTAINS(json.text(), "\"scope\": \"Function Scope [main]\",\n  \"level\": 1,\n  \"symbols\": []");
    CHECK_CONTAINS(json.text(), "\"scope\": \"Block Scope [if-true branch]\",\n      \"level\": 2");
    CHECK_CONTAINS(json.text(), "\"name\": \"x\"");
}

TEST_CASE("symbol json", "the report also has the diagnostics and the summary") {
    auto analyzed = analyze("x: integer;\nx: integer;\n");
    std::string report = symbolsReportJson("prog.bminor", *analyzed.table, analyzed.parsed.diagnostics);
    CHECK_CONTAINS(report, "\"file\": \"prog.bminor\"");
    CHECK_CONTAINS(report, "\"symbols\": {");
    CHECK_CONTAINS(report, "\"code\": \"duplicate-declaration\"");
    CHECK_CONTAINS(report, "\"errors\": 1");
}
