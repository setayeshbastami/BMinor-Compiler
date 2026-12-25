#include "semantic/DeclarationScanner.hpp"

namespace bminor {

DeclarationScanner::DeclarationScanner(SymbolTable& table, DiagnosticEngine& diagnostics)
    : table_(table), diagnostics_(diagnostics) {}

void DeclarationScanner::scan(const Program& program) {
    for (const auto& declaration : program.declarations) {
        if (const auto* function = dynamic_cast<const FuncDecl*>(declaration.get())) {
            scanFunction(*function);
        } else if (const auto* variable = dynamic_cast<const VarDecl*>(declaration.get())) {
            scanVariable(*variable);
        }
    }
}

void DeclarationScanner::report(const Decl& declaration, const std::string& code, const std::string& message) {
    diagnostics_.report(DiagnosticKind::SemanticError, code, declaration.location, declaration.name.size(), message);
}

void DeclarationScanner::scanVariable(const VarDecl& variable) {
    if (const Symbol* existing = table_.lookupCurrent(variable.name)) {
        report(variable, "duplicate-declaration",
               "'" + variable.name + "' is already declared as a " + std::string(symbolKindName(existing->kind)) +
                   " at " + existing->location.lineColumn());
        return;
    }
    Symbol symbol;
    symbol.name = variable.name;
    symbol.kind = SymbolKind::Variable;
    symbol.type = variable.declaredType ? typeFromNode(*variable.declaredType) : errorType();
    symbol.location = variable.location;
    symbol.declaration = &variable;
    symbol.isInitialized = variable.initializer != nullptr;
    table_.link(variable, table_.bind(std::move(symbol)));
}

void DeclarationScanner::scanFunction(const FuncDecl& function) {
    TypeRef type = functionTypeOf(function);
    bool hasBody = !function.isPrototype();
    Symbol* existing = table_.lookupCurrent(function.name);

    if (existing == nullptr) {
        Symbol symbol;
        symbol.name = function.name;
        symbol.kind = SymbolKind::Function;
        symbol.type = type;
        symbol.location = function.location;
        symbol.declaration = &function;
        symbol.isDefined = hasBody;
        if (!hasBody) {
            symbol.prototypeLocation = function.location;
        }
        table_.link(function, table_.bind(std::move(symbol)));
        return;
    }

    if (existing->kind != SymbolKind::Function) {
        report(function, "duplicate-declaration",
               "'" + function.name + "' is already declared as a " + std::string(symbolKindName(existing->kind)) +
                   " at " + existing->location.lineColumn());
        return;
    }

    table_.link(function, *existing);
    bool comparable = !function.hasBrokenHeader && !existing->hasBrokenHeader();
    if (comparable && !sameType(*existing->type, *type)) {
        report(function, "conflicting-declaration",
               "function '" + function.name + "' is declared here as " + typeName(*type) + " but as " +
                   typeName(*existing->type) + " at " + existing->location.lineColumn());
        return;
    }
    if (hasBody && existing->isDefined) {
        report(function, "duplicate-declaration",
               "function '" + function.name + "' is already defined at " + existing->location.lineColumn());
        return;
    }
    if (hasBody) {
        existing->isDefined = true;
        existing->type = type;
        existing->location = function.location;
        existing->declaration = &function;
    } else if (!existing->prototypeLocation) {
        existing->prototypeLocation = function.location;
    }
}

}
