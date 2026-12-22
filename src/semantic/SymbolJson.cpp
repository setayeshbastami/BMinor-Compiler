#include "semantic/SymbolJson.hpp"

#include "common/DiagnosticJson.hpp"

namespace bminor {

namespace {

void writeLocation(JsonWriter& json, const SourceLocation& location) {
    json.beginObject();
    json.key("file");
    json.string(location.fileName());
    json.key("line");
    json.number(location.line);
    json.key("column");
    json.number(location.column);
    json.endObject();
}

void writeSignature(JsonWriter& json, const Type& type) {
    json.beginObject();
    json.key("parameters");
    json.beginArray();
    for (const TypeRef& parameter : type.paramTypes) {
        json.string(typeName(*parameter));
    }
    json.endArray();
    json.key("returns");
    json.string(typeName(*type.returnType));
    json.endObject();
}

}

void writeSymbol(JsonWriter& json, const Symbol& symbol) {
    bool isFunction = symbol.kind == SymbolKind::Function;
    json.beginObject();
    json.key("name");
    json.string(symbol.name);
    json.key("kind");
    json.string(symbolKindName(symbol.kind));
    json.key("type");
    json.string(typeName(*symbol.type));
    json.key("scope");
    json.string(symbol.scope ? scopeTitle(*symbol.scope) : "");
    json.key("definition_loc");
    if (symbol.isPrototypeOnly()) {
        json.null();
    } else {
        writeLocation(json, symbol.location);
    }
    json.key("prototype_loc");
    if (symbol.prototypeLocation) {
        writeLocation(json, *symbol.prototypeLocation);
    } else {
        json.null();
    }
    json.key("references");
    json.beginArray();
    for (const SourceLocation& reference : symbol.references) {
        writeLocation(json, reference);
    }
    json.endArray();
    json.key("signature");
    if (isFunction) {
        writeSignature(json, *symbol.type);
    } else {
        json.null();
    }
    json.key("is_initialized");
    if (isFunction) {
        json.null();
    } else {
        json.boolean(symbol.isInitialized);
    }
    json.key("is_used");
    json.boolean(symbol.isUsed);
    json.endObject();
}

void writeScope(JsonWriter& json, const Scope& scope) {
    json.beginObject();
    json.key("scope");
    json.string(scopeTitle(scope));
    json.key("level");
    json.number(scope.level);
    json.key("symbols");
    json.beginArray();
    for (const auto& symbol : scope.symbols) {
        writeSymbol(json, *symbol);
    }
    json.endArray();
    json.key("children");
    json.beginArray();
    for (const auto& child : scope.children) {
        writeScope(json, *child);
    }
    json.endArray();
    json.endObject();
}

std::string symbolsReportJson(const std::string& fileName, const SymbolTable& table, const DiagnosticEngine& engine) {
    JsonWriter json;
    json.beginObject();
    json.key("file");
    json.string(fileName);
    json.key("symbols");
    writeScope(json, table.global());
    json.key("diagnostics");
    writeDiagnostics(json, engine);
    json.key("summary");
    writeDiagnosticSummary(json, engine);
    json.endObject();
    return json.text() + "\n";
}

}
