#pragma once

#include "common/Diagnostics.hpp"
#include "common/Json.hpp"
#include "semantic/SymbolTable.hpp"

#include <string>

namespace bminor {

void writeSymbol(JsonWriter& json, const Symbol& symbol);
void writeScope(JsonWriter& json, const Scope& scope);
std::string symbolsReportJson(const std::string& fileName, const SymbolTable& table, const DiagnosticEngine& engine);

}
