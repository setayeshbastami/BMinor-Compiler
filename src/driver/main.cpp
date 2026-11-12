#include "common/Diagnostics.hpp"
#include "common/SourceFile.hpp"
#include "driver/CommandLine.hpp"
#include "lexer/Lexer.hpp"
#include "lexer/TokenPrinter.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr int exitSuccess = 0;
constexpr int exitSourceErrors = 1;
constexpr int exitUsageError = 2;

}

int main(int argc, char** argv) {
    using namespace bminor;

    std::string programName = argc > 0 ? argv[0] : "bminor";
    std::vector<std::string> arguments(argv + 1, argv + argc);
    CommandLineResult commandLine = parseCommandLine(arguments);

    if (commandLine.options.showHelp) {
        std::cout << usageText(programName);
        return exitSuccess;
    }
    if (!commandLine.ok) {
        std::cerr << programName << ": " << commandLine.error << '\n' << usageText(programName);
        return exitUsageError;
    }

    std::string loadError;
    std::shared_ptr<const SourceFile> source = SourceFile::fromPath(commandLine.options.inputPath, loadError);
    if (!source) {
        std::cerr << programName << ": " << loadError << '\n';
        return exitUsageError;
    }

    DiagnosticEngine diagnostics;
    Lexer lexer(source, diagnostics);
    std::vector<Token> tokens = lexer.tokenize();

    if (commandLine.options.showTokens) {
        printTokenStream(std::cout, tokens);
    }

    DiagnosticPrinter(*source).printAll(std::cerr, diagnostics);
    return diagnostics.hasErrors() ? exitSourceErrors : exitSuccess;
}
