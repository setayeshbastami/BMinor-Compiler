#include "driver/CommandLine.hpp"

namespace bminor {

CommandLineResult parseCommandLine(const std::vector<std::string>& arguments) {
    CommandLineResult result;
    auto failWith = [&result](std::string message) {
        result.ok = false;
        result.error = std::move(message);
        return result;
    };
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const std::string& argument = arguments[i];
        if (argument == "-h" || argument == "--help") {
            result.options.showHelp = true;
        } else if (argument == "--tokens") {
            result.options.showTokens = true;
        } else if (argument == "--ast") {
            result.options.showAst = true;
        } else if (argument == "--ansi") {
            result.options.showAnsi = true;
        } else if (argument == "--html") {
            if (i + 1 >= arguments.size()) {
                return failWith("option '--html' needs an output file name");
            }
            result.options.htmlPath = arguments[++i];
        } else if (!argument.empty() && argument[0] == '-') {
            return failWith("unknown option '" + argument + "'");
        } else if (result.options.inputPath.empty()) {
            result.options.inputPath = argument;
        } else {
            return failWith("only one input file is allowed");
        }
    }
    if (!result.options.showHelp && result.options.inputPath.empty()) {
        return failWith("no input file");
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
           "  --html <file>     write the highlighted source as a standalone HTML page\n"
           "                    use - as the file name to write the page to standard output\n"
           "  -h, --help        show this help message\n";
}

}
