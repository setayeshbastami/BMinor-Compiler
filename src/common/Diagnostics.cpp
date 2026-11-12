#include "common/Diagnostics.hpp"

#include <algorithm>
#include <ostream>

namespace bminor {

std::string_view diagnosticKindLabel(DiagnosticKind kind) {
    switch (kind) {
    case DiagnosticKind::LexicalError:
        return "lexical error";
    case DiagnosticKind::SyntaxError:
        return "syntax error";
    }
    return "error";
}

void DiagnosticEngine::report(DiagnosticKind kind, const SourceLocation& location, std::size_t length,
                              std::string message) {
    diagnostics_.push_back(Diagnostic{kind, location, length, std::move(message)});
}

std::vector<Diagnostic> DiagnosticEngine::sortedByPosition() const {
    std::vector<Diagnostic> sorted = diagnostics_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Diagnostic& a, const Diagnostic& b) {
        return a.location.offset < b.location.offset;
    });
    return sorted;
}

std::size_t DiagnosticEngine::count(DiagnosticKind kind) const {
    return static_cast<std::size_t>(std::count_if(diagnostics_.begin(), diagnostics_.end(),
                                                  [kind](const Diagnostic& d) { return d.kind == kind; }));
}

DiagnosticPrinter::DiagnosticPrinter(const SourceFile& source, bool showSourceLine)
    : source_(source), showSourceLine_(showSourceLine) {}

std::string DiagnosticPrinter::headline(const Diagnostic& diagnostic) const {
    std::string text = diagnostic.location.toString();
    text += ": ";
    text += diagnosticKindLabel(diagnostic.kind);
    text += ": ";
    text += diagnostic.message;
    return text;
}

void DiagnosticPrinter::print(std::ostream& out, const Diagnostic& diagnostic) const {
    out << headline(diagnostic) << '\n';
    if (!showSourceLine_) {
        return;
    }
    std::string_view line = source_.lineText(diagnostic.location.line);
    std::string number = std::to_string(diagnostic.location.line);
    std::string gutter(number.size(), ' ');
    out << ' ' << number << " | " << line << '\n';

    std::string marker;
    int column = 1;
    std::size_t index = 0;
    while (index < line.size() && column < diagnostic.location.column) {
        marker += (line[index] == '\t') ? '\t' : ' ';
        ++column;
        ++index;
        while (index < line.size() && isUtf8Continuation(static_cast<unsigned char>(line[index]))) {
            ++index;
        }
    }
    marker += '^';
    std::size_t remaining = 0;
    for (std::size_t i = index; i < line.size(); ++i) {
        if (!isUtf8Continuation(static_cast<unsigned char>(line[i]))) {
            ++remaining;
        }
    }
    std::size_t tildes = std::min(diagnostic.length > 0 ? diagnostic.length - 1 : 0,
                                  remaining > 0 ? remaining - 1 : 0);
    marker.append(tildes, '~');
    out << ' ' << gutter << " | " << marker << '\n';
}

void DiagnosticPrinter::printAll(std::ostream& out, const DiagnosticEngine& engine) const {
    for (const Diagnostic& diagnostic : engine.sortedByPosition()) {
        print(out, diagnostic);
    }
}

}
