#include "intellisense/HoverPrinter.hpp"

#include "common/Json.hpp"
#include "semantic/SymbolJson.hpp"

#include <ostream>

namespace bminor {

void printHover(std::ostream& out, const SourceLocation& cursor, const HoverResult& result) {
    out << "cursor: " << cursor.toString() << "\n\n";
    if (result.name.empty()) {
        out << "no name at this position\n";
        return;
    }
    if (result.symbol == nullptr) {
        out << "'" << result.name << "' has no symbol here\n";
        return;
    }
    const Symbol& symbol = *result.symbol;
    out << "name: " << symbol.name << '\n';
    out << "kind: " << symbolKindName(symbol.kind) << '\n';
    out << "type: " << typeName(*symbol.type) << '\n';
    if (symbol.kind == SymbolKind::Function) {
        out << "signature: " << signatureOf(symbol) << '\n';
    }
    out << "scope: " << scopeTitle(*symbol.scope) << '\n';
    if (!symbol.isPrototypeOnly()) {
        out << "declared at: " << symbol.location.toString() << '\n';
    }
    if (symbol.prototypeLocation) {
        out << "prototype at: " << symbol.prototypeLocation->toString() << '\n';
    }
}

std::string hoverJson(const SourceLocation& cursor, const HoverResult& result) {
    JsonWriter json;
    json.beginObject();
    json.key("file");
    json.string(cursor.fileName());
    json.key("line");
    json.number(cursor.line);
    json.key("column");
    json.number(cursor.column);
    json.key("name");
    if (result.name.empty()) {
        json.null();
    } else {
        json.string(result.name);
    }
    json.key("symbol");
    if (result.symbol == nullptr) {
        json.null();
    } else {
        writeSymbol(json, *result.symbol);
    }
    json.endObject();
    return json.text() + "\n";
}

}
