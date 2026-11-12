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
    SyntaxError
};

std::string_view diagnosticKindLabel(DiagnosticKind kind);

struct Diagnostic {
    DiagnosticKind kind;
    SourceLocation location;
    std::size_t length;
    std::string message;
};

class DiagnosticEngine {
public:
    void report(DiagnosticKind kind, const SourceLocation& location, std::size_t length, std::string message);

    const std::vector<Diagnostic>& diagnostics() const { return diagnostics_; }
    std::vector<Diagnostic> sortedByPosition() const;
    std::size_t count() const { return diagnostics_.size(); }
    std::size_t count(DiagnosticKind kind) const;
    bool hasErrors() const { return !diagnostics_.empty(); }

private:
    std::vector<Diagnostic> diagnostics_;
};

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
