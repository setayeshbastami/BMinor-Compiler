#include "driver/CommandLine.hpp"

namespace bminor {

CommandLineResult parseCommandLine(const std::vector<std::string>& arguments) {
    CommandLineResult result;
    for (const std::string& argument : arguments) {
        if (argument == "-h" || argument == "--help") {
            result.options.showHelp = true;
        } else if (argument == "--tokens") {
            result.options.showTokens = true;
        } else if (argument == "--ast") {
            result.options.showAst = true;
        } else if (argument == "--ansi") {
            result.options.showAnsi = true;
        } else if (!argument.empty() && argument[0] == '-') {
            result.ok = false;
            result.error = "unknown option '" + argument + "'";
            return result;
        } else if (result.options.inputPath.empty()) {
            result.options.inputPath = argument;
        } else {
            result.ok = false;
            result.error = "only one input file is allowed";
            return result;
        }
    }
    if (!result.options.showHelp && result.options.inputPath.empty()) {
        result.ok = false;
        result.error = "no input file";
    }
    return result;
}

std::string usageText(const std::string& programName) {
    return "usage: " + programName + " [options] <file.bminor>\n"
           "\n"
           "options:\n"
           "  --tokens          print the token stream produced by the lexer\n"
           "  --ast             print the abstract syntax tree built by the parser\n"
           "  --ansi            print the source with syntax highlighting for the terminal\n"
           "  -h, --help        show this help message\n";
}

}
