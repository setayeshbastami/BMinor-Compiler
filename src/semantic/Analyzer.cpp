#include "semantic/Analyzer.hpp"

#include "semantic/DeclarationScanner.hpp"

namespace bminor {

std::unique_ptr<SymbolTable> analyzeProgram(const Program& program, DiagnosticEngine& diagnostics) {
    auto table = std::make_unique<SymbolTable>();
    DeclarationScanner(*table, diagnostics).scan(program);
    return table;
}

}
