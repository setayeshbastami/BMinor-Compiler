#include "driver/CommandLine.hpp"

#include <algorithm>
#include <cctype>

namespace bminor {

namespace {

bool parseNumber(const std::string& text, int& number) {
    bool digits = !text.empty() && text.size() <= 9 &&
                  std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
    number = digits ? std::stoi(text) : 0;
    return number > 0;
}

bool parsePosition(const std::string& text, int& line, int& column) {
    std::size_t colon = text.find(':');
    return colon != std::string::npos && parseNumber(text.substr(0, colon), line) &&
           parseNumber(text.substr(colon + 1), column);
}

}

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
        } else if (argument == "--typed-ast") {
            result.options.showTypedAst = true;
        } else if (argument == "--symbols") {
            result.options.showSymbols = true;
        } else if (argument == "--ansi") {
            result.options.showAnsi = true;
        } else if (argument == "--check") {
            result.options.check = true;
        } else if (argument == "--json") {
            result.options.json = true;
        } else if (argument == "--complete" || argument == "--hover") {
            Options& options = result.options;
            bool& chosen = argument == "--complete" ? options.complete : options.hover;
            chosen = true;
            if (i + 1 >= arguments.size() ||
                !parsePosition(arguments[++i], options.cursorLine, options.cursorColumn)) {
                return failWith("option '" + argument + "' needs a line and a column such as 3:7");
            }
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
    const Options& options = result.options;
    bool printsText = options.showTokens || options.showAst || options.showTypedAst || options.showAnsi ||
                      options.htmlPath == "-";
    bool printsAnother = printsText || options.showSymbols || options.check || !options.htmlPath.empty();
    if (options.complete && (printsAnother || options.hover)) {
        return failWith("option '--complete' can only be combined with '--json'");
    }
    if (options.hover && printsAnother) {
        return failWith("option '--hover' can only be combined with '--json'");
    }
    if (options.json && printsText) {
        return failWith("option '--json' cannot be combined with an option that prints text to standard output");
    }
    return result;
}

std::string usageText(const std::string& programName) {
    return "usage: " + programName + " [options] <file.bminor>\n"
           "\n"
           "options:\n"
           "  --tokens          print the token stream produced by the lexer\n"
           "  --ast             print the abstract syntax tree built by the parser\n"
           "  --typed-ast       print the tree again with the type of every expression\n"
           "  --symbols         print the symbol table with every scope and the resolved names\n"
           "  --ansi            print the source with syntax highlighting for the terminal\n"
           "  --html <file>     write the highlighted source as a standalone HTML page\n"
           "                    use - as the file name to write the page to standard output\n"
           "  --check           check the program and print every diagnostic and a summary line\n"
           "  --json            print the diagnostics as JSON on standard output\n"
           "                    with --symbols the JSON also holds the symbol table\n"
           "  --complete <line:column>\n"
           "                    print the names that fit at this position of an unfinished program\n"
           "                    with --json the suggestions are printed as JSON\n"
           "  --hover <line:column>\n"
           "                    print the kind and type and declaration of the name at this position\n"
           "                    with --json the symbol is printed as JSON\n"
           "  -h, --help        show this help message\n";
}

}
