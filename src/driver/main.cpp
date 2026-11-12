#include "common/Diagnostics.hpp"
#include "common/SourceFile.hpp"
#include "driver/CommandLine.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr int exitSuccess = 0;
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

    std::cout << source->name() << ": " << source->lineCount() << " lines, " << source->text().size()
              << " bytes\n";
    return exitSuccess;
}
