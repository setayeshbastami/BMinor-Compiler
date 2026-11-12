#include "lexer/TokenPrinter.hpp"

#include <algorithm>
#include <iomanip>
#include <ostream>

namespace bminor {

void printTokenStream(std::ostream& out, const std::vector<Token>& tokens) {
    std::size_t width = 0;
    for (const Token& token : tokens) {
        width = std::max(width, token.location.toString().size());
    }
    for (const Token& token : tokens) {
        out << std::left << std::setw(static_cast<int>(width + 2)) << token.location.toString()
            << formatTokenForStream(token);
        if (token.malformed) {
            out << "  [error]";
        }
        out << '\n';
    }
}

}
