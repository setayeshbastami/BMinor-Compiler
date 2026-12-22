#include "semantic/Analyzer.hpp"

#include "semantic/DeclarationScanner.hpp"
#include "semantic/NameResolver.hpp"

namespace bminor {

std::unique_ptr<SymbolTable> analyzeProgram(Program& program, DiagnosticEngine& diagnostics) {
    auto table = std::make_unique<SymbolTable>();
    DeclarationScanner(*table, diagnostics).scan(program);
    NameResolver(*table, diagnostics).resolve(program);
    return table;
}

}
