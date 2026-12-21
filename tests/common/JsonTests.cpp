#include "common/DiagnosticJson.hpp"
#include "common/Json.hpp"
#include "framework/TestFramework.hpp"
#include "support/LexHelpers.hpp"
#include "support/ParseHelpers.hpp"

using bminor::JsonWriter;
using bminor::jsonQuote;

TEST_CASE("json", "strings are quoted and escaped") {
    CHECK_EQ(jsonQuote("plain"), "\"plain\"");
    CHECK_EQ(jsonQuote("say \"hi\""), "\"say \\\"hi\\\"\"");
    CHECK_EQ(jsonQuote("a\\b"), "\"a\\\\b\"");
    CHECK_EQ(jsonQuote("line\nnext\ttab\rback"), "\"line\\nnext\\ttab\\rback\"");
    CHECK_EQ(jsonQuote(std::string("\x01\x1f\x7f", 3)), "\"\\u0001\\u001f\\u007f\"");
    CHECK_EQ(jsonQuote(""), "\"\"");
}

TEST_CASE("json", "utf-8 text is kept as it is") {
    CHECK_EQ(jsonQuote("caf\xC3\xA9"), "\"caf\xC3\xA9\"");
}

TEST_CASE("json", "empty containers stay on one line") {
    JsonWriter object;
    object.beginObject();
    object.endObject();
    CHECK_EQ(object.text(), "{}");
    JsonWriter array;
    array.beginArray();
    array.endArray();
    CHECK_EQ(array.text(), "[]");
}

TEST_CASE("json", "values of every kind") {
    JsonWriter json;
    json.beginArray();
    json.string("x");
    json.number(-42);
    json.number(9223372036854775807);
    json.boolean(true);
    json.boolean(false);
    json.null();
    json.endArray();
    CHECK_EQ(json.text(), "[\n  \"x\",\n  -42,\n  9223372036854775807,\n  true,\n  false,\n  null\n]");
}

TEST_CASE("json", "nested containers are indented by two spaces") {
    JsonWriter json;
    json.beginObject();
    json.key("name");
    json.string("main");
    json.key("params");
    json.beginArray();
    json.endArray();
    json.key("scope");
    json.beginObject();
    json.key("level");
    json.number(1);
    json.key("names");
    json.beginArray();
    json.string("a");
    json.string("b");
    json.endArray();
    json.endObject();
    json.endObject();
    CHECK_EQ(json.text(), "{\n"
                          "  \"name\": \"main\",\n"
                          "  \"params\": [],\n"
                          "  \"scope\": {\n"
                          "    \"level\": 1,\n"
                          "    \"names\": [\n"
                          "      \"a\",\n"
                          "      \"b\"\n"
                          "    ]\n"
                          "  }\n"
                          "}");
}

TEST_CASE("json", "keys are escaped too") {
    JsonWriter json;
    json.beginObject();
    json.key("a\"b");
    json.number(1);
    json.endObject();
    CHECK_EQ(json.text(), "{\n  \"a\\\"b\": 1\n}");
}

TEST_CASE("json", "one diagnostic has every field") {
    auto result = bmtest::lexText("x: integer = 5@;");
    REQUIRE_EQ(result.diagnostics.count(), std::size_t{1});
    JsonWriter json;
    bminor::writeDiagnostic(json, result.diagnostics.diagnostics()[0]);
    CHECK_EQ(json.text(), "{\n"
                          "  \"severity\": \"error\",\n"
                          "  \"phase\": \"lexical\",\n"
                          "  \"code\": \"unrecognized-character\",\n"
                          "  \"message\": \"invalid character '@'\",\n"
                          "  \"file\": \"test.bminor\",\n"
                          "  \"line\": 1,\n"
                          "  \"column\": 15,\n"
                          "  \"length\": 1\n"
                          "}");
}

TEST_CASE("json", "report of a clean file") {
    auto result = bmtest::parseText("x: integer = 5;");
    CHECK_EQ(bminor::diagnosticsReportJson("test.bminor", result.diagnostics), "{\n"
                                                                              "  \"file\": \"test.bminor\",\n"
                                                                              "  \"diagnostics\": [],\n"
                                                                              "  \"summary\": {\n"
                                                                              "    \"errors\": 0,\n"
                                                                              "    \"warnings\": 0,\n"
                                                                              "    \"infos\": 0\n"
                                                                              "  }\n"
                                                                              "}\n");
}

TEST_CASE("json", "report lists diagnostics in source order with a summary") {
    auto result = bmtest::parseText("x: integer = 5\ny: string = \"open;");
    std::string report = bminor::diagnosticsReportJson("test.bminor", result.diagnostics);
    CHECK_CONTAINS(report, "\"code\": \"missing-delimiter\"");
    CHECK_CONTAINS(report, "\"code\": \"unterminated-string\"");
    CHECK(report.find("missing-delimiter") < report.find("unterminated-string"));
    CHECK_CONTAINS(report, "\"errors\": 2");
    CHECK_CONTAINS(report, "\"warnings\": 0");
}

TEST_CASE("json", "summary counts warnings and infos apart from errors") {
    bminor::DiagnosticEngine engine;
    bminor::SourceLocation where;
    engine.report(bminor::DiagnosticKind::SemanticWarning, "shadowed-symbol", where, 1, "w");
    engine.report(bminor::DiagnosticKind::SemanticInfo, "unused-variable", where, 1, "i");
    engine.report(bminor::DiagnosticKind::SemanticInfo, "unused-variable", where, 1, "j");
    JsonWriter json;
    bminor::writeDiagnosticSummary(json, engine);
    CHECK_EQ(json.text(), "{\n  \"errors\": 0,\n  \"warnings\": 1,\n  \"infos\": 2\n}");
}
