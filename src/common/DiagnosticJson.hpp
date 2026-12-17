#pragma once

#include "common/Diagnostics.hpp"
#include "common/Json.hpp"

#include <string>

namespace bminor {

void writeDiagnostic(JsonWriter& json, const Diagnostic& diagnostic);
void writeDiagnostics(JsonWriter& json, const DiagnosticEngine& engine);
void writeDiagnosticSummary(JsonWriter& json, const DiagnosticEngine& engine);
std::string diagnosticsReportJson(const std::string& fileName, const DiagnosticEngine& engine);

}
