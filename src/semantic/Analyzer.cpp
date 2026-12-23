#include "semantic/Analyzer.hpp"

#include "semantic/DeclarationScanner.hpp"
#include "semantic/NameResolver.hpp"
#include "semantic/TypeChecker.hpp"
#include "semantic/UsageChecker.hpp"

namespace bminor {

std::unique_ptr<SymbolTable> analyzeProgram(Program& program, DiagnosticEngine& diagnostics) {
    auto table = std::make_unique<SymbolTable>();
    DeclarationScanner(*table, diagnostics).scan(program);
    NameResolver(*table, diagnostics).resolve(program);
    TypeChecker(*table, diagnostics).check(program);
    bool treeIsComplete = diagnostics.count(DiagnosticKind::LexicalError) == 0 &&
                          diagnostics.count(DiagnosticKind::SyntaxError) == 0;
    UsageChecker(*table, diagnostics).check(program, treeIsComplete);
    return table;
}

}
