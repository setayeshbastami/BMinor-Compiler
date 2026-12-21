#include "common/DiagnosticJson.hpp"

namespace bminor {

void writeDiagnostic(JsonWriter& json, const Diagnostic& diagnostic) {
    json.beginObject();
    json.key("severity");
    json.string(severityName(diagnostic.severity()));
    json.key("phase");
    json.string(phaseName(diagnostic.phase()));
    json.key("code");
    json.string(diagnostic.code);
    json.key("message");
    json.string(diagnostic.message);
    json.key("file");
    json.string(diagnostic.location.fileName());
    json.key("line");
    json.number(diagnostic.location.line);
    json.key("column");
    json.number(diagnostic.location.column);
    json.key("length");
    json.number(static_cast<std::int64_t>(diagnostic.length));
    json.endObject();
}

void writeDiagnostics(JsonWriter& json, const DiagnosticEngine& engine) {
    json.beginArray();
    for (const Diagnostic& diagnostic : engine.sortedByPosition()) {
        writeDiagnostic(json, diagnostic);
    }
    json.endArray();
}

void writeDiagnosticSummary(JsonWriter& json, const DiagnosticEngine& engine) {
    json.beginObject();
    json.key("errors");
    json.number(static_cast<std::int64_t>(engine.count(Severity::Error)));
    json.key("warnings");
    json.number(static_cast<std::int64_t>(engine.count(Severity::Warning)));
    json.key("infos");
    json.number(static_cast<std::int64_t>(engine.count(Severity::Info)));
    json.endObject();
}

std::string diagnosticsReportJson(const std::string& fileName, const DiagnosticEngine& engine) {
    JsonWriter json;
    json.beginObject();
    json.key("file");
    json.string(fileName);
    json.key("diagnostics");
    writeDiagnostics(json, engine);
    json.key("summary");
    writeDiagnosticSummary(json, engine);
    json.endObject();
    return json.text() + "\n";
}

}
