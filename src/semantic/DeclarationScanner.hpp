#pragma once

#include "ast/Ast.hpp"
#include "common/Diagnostics.hpp"
#include "semantic/SymbolTable.hpp"

#include <string>

namespace bminor {

class DeclarationScanner {
public:
    DeclarationScanner(SymbolTable& table, DiagnosticEngine& diagnostics);

    void scan(const Program& program);

private:
    void scanVariable(const VarDecl& variable);
    void scanFunction(const FuncDecl& function);
    void report(const Decl& declaration, const std::string& code, const std::string& message);

    SymbolTable& table_;
    DiagnosticEngine& diagnostics_;
};

}
