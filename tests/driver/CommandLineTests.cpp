#include "driver/CommandLine.hpp"
#include "framework/TestFramework.hpp"

using bminor::parseCommandLine;

TEST_CASE("command line", "input file with tokens option") {
    auto result = parseCommandLine({"--tokens", "prog.bminor"});
    CHECK(result.ok);
    CHECK(result.options.showTokens);
    CHECK_FALSE(result.options.showHelp);
    CHECK_EQ(result.options.inputPath, "prog.bminor");
}

TEST_CASE("command line", "ast option") {
    auto result = parseCommandLine({"--ast", "--tokens", "prog.bminor"});
    CHECK(result.ok);
    CHECK(result.options.showAst);
    CHECK(result.options.showTokens);
    CHECK(bminor::usageText("bminor").find("--ast") != std::string::npos);
}

TEST_CASE("command line", "typed tree option") {
    auto result = parseCommandLine({"--typed-ast", "prog.bminor"});
    CHECK(result.ok);
    CHECK(result.options.showTypedAst);
    CHECK_FALSE(result.options.showAst);
    CHECK_FALSE(parseCommandLine({"--ast", "prog.bminor"}).options.showTypedAst);
    CHECK_CONTAINS(bminor::usageText("bminor"), "--typed-ast");
}

TEST_CASE("command line", "symbols option") {
    auto result = parseCommandLine({"--symbols", "prog.bminor"});
    CHECK(result.ok);
    CHECK(result.options.showSymbols);
    CHECK_FALSE(parseCommandLine({"prog.bminor"}).options.showSymbols);
    CHECK_CONTAINS(bminor::usageText("bminor"), "--symbols");
}

TEST_CASE("command line", "ansi option") {
    auto result = parseCommandLine({"--ansi", "prog.bminor"});
    CHECK(result.ok);
    CHECK(result.options.showAnsi);
    CHECK(bminor::usageText("bminor").find("--ansi") != std::string::npos);
}

TEST_CASE("command line", "html option takes a file name") {
    auto result = parseCommandLine({"prog.bminor", "--html", "out.html"});
    CHECK(result.ok);
    CHECK_EQ(result.options.htmlPath, "out.html");
    CHECK_EQ(result.options.inputPath, "prog.bminor");

    auto toStdout = parseCommandLine({"--html", "-", "prog.bminor"});
    CHECK(toStdout.ok);
    CHECK_EQ(toStdout.options.htmlPath, "-");

    auto missing = parseCommandLine({"prog.bminor", "--html"});
    CHECK_FALSE(missing.ok);
    CHECK_EQ(missing.error, "option '--html' needs an output file name");
}

TEST_CASE("command line", "option order does not matter") {
    auto result = parseCommandLine({"prog.bminor", "--tokens"});
    CHECK(result.ok);
    CHECK(result.options.showTokens);
    CHECK_EQ(result.options.inputPath, "prog.bminor");
}

TEST_CASE("command line", "help needs no input file") {
    CHECK(parseCommandLine({"--help"}).ok);
    CHECK(parseCommandLine({"-h"}).options.showHelp);
}

TEST_CASE("command line", "missing input file") {
    auto result = parseCommandLine({});
    CHECK_FALSE(result.ok);
    CHECK_EQ(result.error, "no input file");
}

TEST_CASE("command line", "unknown option") {
    auto result = parseCommandLine({"--colour", "prog.bminor"});
    CHECK_FALSE(result.ok);
    CHECK_EQ(result.error, "unknown option '--colour'");
}

TEST_CASE("command line", "two input files") {
    auto result = parseCommandLine({"a.bminor", "b.bminor"});
    CHECK_FALSE(result.ok);
    CHECK_EQ(result.error, "only one input file is allowed");
}

TEST_CASE("command line", "usage text lists the options") {
    std::string usage = bminor::usageText("bminor");
    CHECK_CONTAINS(usage, "usage: bminor [options] <file.bminor>");
    CHECK_CONTAINS(usage, "--tokens");
    CHECK_CONTAINS(usage, "--help");
    CHECK_CONTAINS(usage, "--check");
    CHECK_CONTAINS(usage, "--json");
}

TEST_CASE("command line", "check and json options") {
    auto check = parseCommandLine({"--check", "prog.bminor"});
    CHECK(check.ok);
    CHECK(check.options.check);
    CHECK_FALSE(check.options.json);

    auto both = parseCommandLine({"prog.bminor", "--json", "--check"});
    CHECK(both.ok);
    CHECK(both.options.check);
    CHECK(both.options.json);

    auto jsonOnly = parseCommandLine({"--json", "prog.bminor"});
    CHECK(jsonOnly.ok);
    CHECK(jsonOnly.options.json);
}

TEST_CASE("command line", "json output cannot share standard output with text") {
    const std::string message = "option '--json' cannot be combined with an option that prints text to standard output";
    CHECK_EQ(parseCommandLine({"--json", "--tokens", "prog.bminor"}).error, message);
    CHECK_EQ(parseCommandLine({"--json", "--ast", "prog.bminor"}).error, message);
    CHECK_EQ(parseCommandLine({"--json", "--typed-ast", "prog.bminor"}).error, message);
    CHECK_EQ(parseCommandLine({"--ansi", "--json", "prog.bminor"}).error, message);
    CHECK_EQ(parseCommandLine({"--json", "--html", "-", "prog.bminor"}).error, message);
    CHECK(parseCommandLine({"--json", "--html", "out.html", "prog.bminor"}).ok);
    CHECK(parseCommandLine({"--check", "--ast", "prog.bminor"}).ok);
    CHECK(parseCommandLine({"--json", "--symbols", "prog.bminor"}).ok);
}

TEST_CASE("command line", "complete option takes a position") {
    auto result = parseCommandLine({"--complete", "12:7", "prog.bminor"});
    CHECK(result.ok);
    CHECK(result.options.complete);
    CHECK_EQ(result.options.cursorLine, 12);
    CHECK_EQ(result.options.cursorColumn, 7);
    CHECK_EQ(result.options.inputPath, "prog.bminor");
    CHECK(parseCommandLine({"--complete", "12:7", "--json", "prog.bminor"}).ok);
    CHECK_CONTAINS(bminor::usageText("bminor"), "--complete");
}

TEST_CASE("command line", "complete option rejects a wrong position") {
    const std::string message = "option '--complete' needs a line and a column such as 3:7";
    for (const char* position : {"", "7", "3:", ":7", "0:1", "3:x", "-1:2", "3:7:1", "99999999999:1"}) {
        CHECK_EQ(parseCommandLine({"--complete", position, "prog.bminor"}).error, message);
    }
    CHECK_EQ(parseCommandLine({"prog.bminor", "--complete"}).error, message);
}

TEST_CASE("command line", "complete option is used alone or with json") {
    const std::string message = "option '--complete' can only be combined with '--json'";
    for (const char* option : {"--tokens", "--ast", "--typed-ast", "--symbols", "--ansi", "--check"}) {
        CHECK_EQ(parseCommandLine({option, "--complete", "3:7", "prog.bminor"}).error, message);
    }
}

TEST_CASE("command line", "hover option takes a position") {
    auto result = parseCommandLine({"--hover", "4:15", "--json", "prog.bminor"});
    CHECK(result.ok);
    CHECK(result.options.hover);
    CHECK_FALSE(result.options.complete);
    CHECK_EQ(result.options.cursorLine, 4);
    CHECK_EQ(result.options.cursorColumn, 15);
    CHECK_CONTAINS(bminor::usageText("bminor"), "--hover");
    const std::string message = "option '--hover' needs a line and a column such as 3:7";
    CHECK_EQ(parseCommandLine({"--hover", "prog.bminor"}).error, message);
    CHECK_EQ(parseCommandLine({"prog.bminor", "--hover"}).error, message);
}

TEST_CASE("command line", "hover option is used alone or with json") {
    const std::string message = "option '--hover' can only be combined with '--json'";
    for (const char* option : {"--tokens", "--ast", "--typed-ast", "--symbols", "--ansi", "--check"}) {
        CHECK_EQ(parseCommandLine({"--hover", "3:7", option, "prog.bminor"}).error, message);
    }
    CHECK_EQ(parseCommandLine({"--hover", "3:7", "--complete", "3:7", "prog.bminor"}).error,
             "option '--complete' can only be combined with '--json'");
}
