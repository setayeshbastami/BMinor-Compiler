#pragma once

#include "ast/Ast.hpp"
#include "common/Diagnostics.hpp"
#include "semantic/SymbolTable.hpp"

#include <memory>

namespace bminor {

std::unique_ptr<SymbolTable> analyzeProgram(const Program& program, DiagnosticEngine& diagnostics);

}
