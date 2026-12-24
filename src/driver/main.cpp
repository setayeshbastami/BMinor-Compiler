#include "ast/AstPrinter.hpp"
#include "common/DiagnosticJson.hpp"
#include "common/Diagnostics.hpp"
#include "common/SourceFile.hpp"
#include "driver/CommandLine.hpp"
#include "highlight/AnsiRenderer.hpp"
#include "highlight/Highlighter.hpp"
#include "highlight/HtmlRenderer.hpp"
#include "intellisense/CompletionPrinter.hpp"
#include "intellisense/HoverPrinter.hpp"
#include "lexer/Lexer.hpp"
#include "lexer/TokenPrinter.hpp"
#include "parser/Parser.hpp"
#include "semantic/Analyzer.hpp"
#include "semantic/SymbolJson.hpp"
#include "semantic/SymbolPrinter.hpp"

#include <fstream>
#include <iostream>
#include <optional>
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

    SourceLocation cursor;
    if (commandLine.options.complete || commandLine.options.hover) {
        cursor.file = source->sharedName();
        cursor.line = commandLine.options.cursorLine;
        cursor.column = commandLine.options.cursorColumn;
        std::optional<std::size_t> offset = source->offsetAt(cursor.line, cursor.column);
        if (!offset) {
            std::cerr << programName << ": position " << cursor.lineColumn() << " is outside the file\n";
            return exitUsageError;
        }
        cursor.offset = *offset;
    }

    DiagnosticEngine diagnostics;
    Lexer lexer(source, diagnostics);
    std::vector<Token> tokens = lexer.tokenize();

    Parser parser(tokens, diagnostics);
    std::unique_ptr<Program> program = parser.parseProgram();
    std::unique_ptr<SymbolTable> symbols = analyzeProgram(*program, diagnostics);

    if (commandLine.options.complete) {
        CompletionResult completion = completeAt(tokens, *symbols, cursor.offset);
        if (commandLine.options.json) {
            std::cout << completionJson(cursor, completion);
        } else {
            printCompletion(std::cout, cursor, completion);
        }
        return exitSuccess;
    }
    if (commandLine.options.hover) {
        HoverResult hover = hoverAt(tokens, *program, *symbols, cursor.offset);
        if (commandLine.options.json) {
            std::cout << hoverJson(cursor, hover);
        } else {
            printHover(std::cout, cursor, hover);
        }
        return exitSuccess;
    }

    if (commandLine.options.showTokens) {
        printTokenStream(std::cout, tokens);
    }
    if (commandLine.options.showAst) {
        printAst(std::cout, *program);
    }
    if (commandLine.options.showTypedAst) {
        printAst(std::cout, *program, true);
    }
    if (commandLine.options.showSymbols && !commandLine.options.json) {
        printSymbolTable(std::cout, *symbols);
    }
    std::vector<HighlightSpan> spans;
    if (commandLine.options.showAnsi || !commandLine.options.htmlPath.empty()) {
        spans = highlightTokens(tokens, program.get(), diagnostics);
    }
    if (commandLine.options.showAnsi) {
        std::cout << renderAnsi(source->text(), spans);
    }

    if (commandLine.options.json) {
        std::cout << (commandLine.options.showSymbols
                          ? symbolsReportJson(source->name(), *symbols, diagnostics)
                          : diagnosticsReportJson(source->name(), diagnostics));
    } else if (commandLine.options.check) {
        DiagnosticPrinter(*source).printAll(std::cout, diagnostics);
        std::cout << summaryLine(diagnostics) << '\n';
    } else {
        DiagnosticPrinter(*source).printAll(std::cerr, diagnostics);
    }

    const std::string& htmlPath = commandLine.options.htmlPath;
    if (!htmlPath.empty()) {
        std::string page = renderHtmlPage(*source, spans, diagnostics);
        if (htmlPath == "-") {
            std::cout << page;
        } else {
            std::ofstream output(htmlPath, std::ios::out | std::ios::binary | std::ios::trunc);
            output << page;
            output.close();
            if (!output) {
                std::cerr << programName << ": cannot write file '" << htmlPath << "'\n";
                return exitUsageError;
            }
        }
    }
    return diagnostics.hasErrors() ? exitSourceErrors : exitSuccess;
}
