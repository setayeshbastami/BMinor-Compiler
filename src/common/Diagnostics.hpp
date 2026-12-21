#pragma once

#include "common/SourceFile.hpp"
#include "common/SourceLocation.hpp"

#include <cstddef>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

enum class DiagnosticKind {
    LexicalError,
    SyntaxError,
    SemanticError,
    SemanticWarning,
    SemanticInfo
};

enum class Severity {
    Error,
    Warning,
    Info
};

enum class Phase {
    Lexical,
    Syntax,
    Semantic
};

std::string_view diagnosticKindLabel(DiagnosticKind kind);
Severity severityOf(DiagnosticKind kind);
Phase phaseOf(DiagnosticKind kind);
std::string_view severityName(Severity severity);
std::string_view phaseName(Phase phase);

struct Diagnostic {
    DiagnosticKind kind;
    std::string code;
    SourceLocation location;
    std::size_t length;
    std::string message;

    Severity severity() const { return severityOf(kind); }
    Phase phase() const { return phaseOf(kind); }
};

class DiagnosticEngine {
public:
    void report(DiagnosticKind kind, std::string code, const SourceLocation& location, std::size_t length,
                std::string message);

    const std::vector<Diagnostic>& diagnostics() const { return diagnostics_; }
    std::vector<Diagnostic> sortedByPosition() const;
    std::size_t count() const { return diagnostics_.size(); }
    std::size_t count(DiagnosticKind kind) const;
    std::size_t count(Severity severity) const;
    bool hasErrors() const { return count(Severity::Error) > 0; }

private:
    std::vector<Diagnostic> diagnostics_;
};

std::string summaryLine(const DiagnosticEngine& engine);

class DiagnosticPrinter {
public:
    explicit DiagnosticPrinter(const SourceFile& source, bool showSourceLine = true);

    std::string headline(const Diagnostic& diagnostic) const;
    void print(std::ostream& out, const Diagnostic& diagnostic) const;
    void printAll(std::ostream& out, const DiagnosticEngine& engine) const;

private:
    const SourceFile& source_;
    bool showSourceLine_;
};

}
