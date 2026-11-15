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
}
