#pragma once

#include <string>
#include <vector>

namespace bminor {

struct Options {
    std::string inputPath;
    bool showHelp = false;
    bool showTokens = false;
    bool showAst = false;
    bool showTypedAst = false;
    bool showAnsi = false;
    bool showSymbols = false;
    bool check = false;
    bool json = false;
    std::string htmlPath;
};

struct CommandLineResult {
    Options options;
    bool ok = true;
    std::string error;
};

CommandLineResult parseCommandLine(const std::vector<std::string>& arguments);
std::string usageText(const std::string& programName);

}
