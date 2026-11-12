#pragma once

#include "lexer/Token.hpp"

#include <iosfwd>
#include <vector>

namespace bminor {

void printTokenStream(std::ostream& out, const std::vector<Token>& tokens);

}
