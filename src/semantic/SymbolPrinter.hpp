#pragma once

#include "semantic/SymbolTable.hpp"

#include <ostream>

namespace bminor {

void printSymbolTable(std::ostream& out, const SymbolTable& table);

}
