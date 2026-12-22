#include "semantic/SymbolPrinter.hpp"

#include <algorithm>

namespace bminor {

namespace {

std::string padded(std::string text, std::size_t width) {
    if (text.size() < width) {
        text.append(width - text.size(), ' ');
    }
    return text;
}

std::string quoted(const std::string& name) {
    return "'" + name + "'";
}

std::string tagOf(const Symbol& symbol) {
    switch (symbol.kind) {
    case SymbolKind::Variable: return "[var]";
    case SymbolKind::Function: return "[function]";
    case SymbolKind::Parameter: return "[param]";
    }
    return "[var]";
}

std::string placeOf(const Symbol& symbol) {
    return (symbol.isPrototypeOnly() ? "prototype at " : "defined at ") + symbol.location.lineColumn();
}

std::string detailsOf(const Symbol& symbol) {
    if (symbol.kind != SymbolKind::Function) {
        return std::string(symbol.isInitialized ? "initialized" : "uninitialized") +
               (symbol.isUsed ? ", used" : ", unused");
    }
    if (symbol.isDefined && symbol.prototypeLocation) {
        return "prototype at " + symbol.prototypeLocation->lineColumn();
    }
    return "";
}

void printSymbols(std::ostream& out, const Scope& scope, const std::string& indent) {
    std::size_t nameWidth = 0;
    std::size_t typeWidth = 0;
    std::size_t placeWidth = 0;
    for (const auto& symbol : scope.symbols) {
        nameWidth = std::max(nameWidth, quoted(symbol->name).size());
        typeWidth = std::max(typeWidth, typeName(*symbol->type).size());
        placeWidth = std::max(placeWidth, placeOf(*symbol).size());
    }
    for (const auto& symbol : scope.symbols) {
        std::string details = detailsOf(*symbol);
        out << indent << padded(tagOf(*symbol), 10) << "  " << padded(quoted(symbol->name), nameWidth) << " : "
            << padded(typeName(*symbol->type), typeWidth) << "  ";
        if (details.empty()) {
            out << placeOf(*symbol) << '\n';
        } else {
            out << padded(placeOf(*symbol), placeWidth) << "  " << details << '\n';
        }
    }
    if (scope.symbols.empty()) {
        out << indent << "(no new declarations)\n";
    }
}

void printUses(std::ostream& out, const Scope& scope, const std::string& indent) {
    if (scope.uses.empty()) {
        return;
    }
    std::size_t nameWidth = 0;
    std::size_t whereWidth = 0;
    for (const NameUse& use : scope.uses) {
        nameWidth = std::max(nameWidth, quoted(use.symbol->name).size());
        whereWidth = std::max(whereWidth, use.location.lineColumn().size());
    }
    out << indent << "-- References resolved in Pass 2 --\n";
    for (const NameUse& use : scope.uses) {
        out << indent << (use.isCall ? "call " : "use  ") << padded(quoted(use.symbol->name), nameWidth) << " at "
            << padded(use.location.lineColumn(), whereWidth) << "  -> resolves to " << tagOf(*use.symbol) << ' '
            << placeOf(*use.symbol) << '\n';
    }
}

void printScope(std::ostream& out, const Scope& scope) {
    std::string indent(static_cast<std::size_t>(scope.level) * 2, ' ');
    out << indent << scopeKindName(scope.kind);
    if (!scope.label.empty()) {
        out << " [" << scope.label << ']';
    }
    out << '\n';
    printSymbols(out, scope, indent + "  ");
    printUses(out, scope, indent + "  ");
    for (const auto& child : scope.children) {
        printScope(out, *child);
    }
}

}

void printSymbolTable(std::ostream& out, const SymbolTable& table) {
    printScope(out, table.global());
}

}
