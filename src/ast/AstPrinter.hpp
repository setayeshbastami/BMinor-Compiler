#pragma once

#include "ast/Ast.hpp"

#include <iosfwd>
#include <string>

namespace bminor {

void printAst(std::ostream& out, Node& root);
std::string astToString(Node& root);
std::string escapeLiteralText(std::string_view text, char quote);

}
