#include "highlight/HtmlRenderer.hpp"

namespace bminor {

namespace {

constexpr std::string_view replacementCharacter = "&#xFFFD;";

constexpr std::string_view styleSheet = R"(:root {
  color-scheme: dark;
}
body {
  margin: 0;
  background: #1b1d23;
  color: #e6e6e6;
  font-family: "Segoe UI", system-ui, sans-serif;
}
header {
  padding: 14px 24px;
  border-bottom: 1px solid #2f333d;
}
h1 {
  margin: 0;
  font-size: 17px;
  font-weight: 600;
  overflow-wrap: anywhere;
}
.summary {
  margin-top: 4px;
  font-size: 13px;
  color: #9aa0aa;
}
.summary.bad {
  color: #ff8080;
}
.listing {
  display: flex;
  overflow-x: auto;
  padding: 14px 0;
}
pre {
  margin: 0;
  font-family: "Cascadia Code", Consolas, "DejaVu Sans Mono", monospace;
  font-size: 14px;
  line-height: 1.55;
  tab-size: 4;
}
.lines {
  padding: 0 14px 0 24px;
  text-align: right;
  color: #5c6370;
  border-right: 1px solid #2f333d;
  user-select: none;
}
.lines span {
  display: block;
}
.lines span:target {
  color: #ffd27a;
}
.code {
  padding: 0 24px;
}
.kw {
  color: #5ea1ff;
  font-weight: bold;
}
.type {
  color: #4ec9c0;
}
.fn {
  color: #e8c35a;
}
.var {
  color: #e6e6e6;
}
.int,
.bool {
  color: #f39c4a;
}
.str,
.chr {
  color: #a6cc70;
}
.op {
  color: #c4c8d0;
}
.punc {
  color: #e6e6e6;
}
.cmt {
  color: #7f8590;
  font-style: italic;
}
.err {
  color: #ff6b6b;
  text-decoration: underline wavy #ff4f4f;
  text-decoration-skip-ink: none;
  text-underline-offset: 3px;
}
.diagnostics,
.legend {
  padding: 0 24px 16px;
  font-size: 13px;
}
h2 {
  font-size: 14px;
  font-weight: 600;
  margin: 14px 0 8px;
}
.diagnostics ol {
  margin: 0;
  padding-left: 22px;
}
.diagnostics li {
  margin: 3px 0;
}
.diagnostics a {
  color: #8ab4f8;
  font-family: "Cascadia Code", Consolas, monospace;
}
.legend div {
  display: flex;
  flex-wrap: wrap;
  gap: 6px 16px;
  font-family: "Cascadia Code", Consolas, monospace;
}
)";

std::size_t validUtf8Length(std::string_view text, std::size_t index) {
    auto byte = [&](std::size_t at) { return at < text.size() ? static_cast<unsigned char>(text[at]) : 0u; };
    auto continuation = [](unsigned value, unsigned low, unsigned high) { return value >= low && value <= high; };
    unsigned first = byte(index);
    if (first < 0x80) {
        return 1;
    }
    if (first >= 0xC2 && first <= 0xDF) {
        return continuation(byte(index + 1), 0x80, 0xBF) ? 2 : 0;
    }
    if (first >= 0xE0 && first <= 0xEF) {
        unsigned low = first == 0xE0 ? 0xA0 : 0x80;
        unsigned high = first == 0xED ? 0x9F : 0xBF;
        return continuation(byte(index + 1), low, high) && continuation(byte(index + 2), 0x80, 0xBF) ? 3 : 0;
    }
    if (first >= 0xF0 && first <= 0xF4) {
        unsigned low = first == 0xF0 ? 0x90 : 0x80;
        unsigned high = first == 0xF4 ? 0x8F : 0xBF;
        return continuation(byte(index + 1), low, high) && continuation(byte(index + 2), 0x80, 0xBF) &&
                       continuation(byte(index + 3), 0x80, 0xBF)
                   ? 4
                   : 0;
    }
    return 0;
}

std::string plural(std::size_t count, const char* word) {
    return std::to_string(count) + " " + word + (count == 1 ? "" : "s");
}

std::string summaryText(const DiagnosticEngine& diagnostics) {
    const std::pair<DiagnosticKind, const char*> parts[] = {
        {DiagnosticKind::LexicalError, "lexical error"},     {DiagnosticKind::SyntaxError, "syntax error"},
        {DiagnosticKind::SemanticError, "semantic error"},   {DiagnosticKind::SemanticWarning, "warning"},
        {DiagnosticKind::SemanticInfo, "info"}};
    std::string text;
    for (const auto& [kind, word] : parts) {
        std::size_t count = diagnostics.count(kind);
        if (count > 0) {
            text += (text.empty() ? "" : " and ") + plural(count, word);
        }
    }
    return text.empty() ? "no errors" : text;
}

std::size_t visibleLineCount(const SourceFile& source) {
    const std::string& text = source.text();
    std::size_t lines = source.lineCount();
    if (!text.empty() && text.back() == '\n' && lines > 1) {
        --lines;
    }
    return lines;
}

}

std::string escapeHtml(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    std::size_t index = 0;
    while (index < text.size()) {
        char c = text[index];
        std::size_t length = validUtf8Length(text, index);
        if (length == 0) {
            out += replacementCharacter;
            ++index;
            continue;
        }
        if (length > 1) {
            out.append(text.substr(index, length));
            index += length;
            continue;
        }
        unsigned char value = static_cast<unsigned char>(c);
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&#39;"; break;
        case '\t':
        case '\n':
        case '\r': out += c; break;
        default:
            if (value < 0x20 || value == 0x7F) {
                out += replacementCharacter;
            } else {
                out += c;
            }
        }
        ++index;
    }
    return out;
}

std::string htmlClassFor(HighlightClass kind, bool error) {
    std::string name;
    switch (kind) {
    case HighlightClass::Integer: name = "lit int"; break;
    case HighlightClass::String: name = "lit str"; break;
    case HighlightClass::Char: name = "lit chr"; break;
    case HighlightClass::Boolean: name = "lit bool"; break;
    case HighlightClass::Invalid: return "err";
    default: name = std::string(highlightClassName(kind)); break;
    }
    if (error) {
        name += " err";
    }
    return name;
}

std::string renderHtmlCode(std::string_view text, const std::vector<HighlightSpan>& spans) {
    std::string out;
    std::size_t position = 0;
    for (const HighlightSpan& span : spans) {
        if (span.offset < position || span.offset + span.length > text.size()) {
            continue;
        }
        out += escapeHtml(text.substr(position, span.offset - position));
        out += "<span class=\"" + htmlClassFor(span.kind, span.error) + "\"";
        if (!span.messages.empty()) {
            std::string tooltip;
            for (const std::string& message : span.messages) {
                tooltip += (tooltip.empty() ? "" : "\n") + message;
            }
            out += " title=\"" + escapeHtml(tooltip) + "\"";
        }
        out += ">" + escapeHtml(text.substr(span.offset, span.length)) + "</span>";
        position = span.offset + span.length;
    }
    out += escapeHtml(text.substr(position));
    return out;
}

std::string renderHtmlPage(const SourceFile& source, const std::vector<HighlightSpan>& spans,
                           const DiagnosticEngine& diagnostics) {
    std::string name = escapeHtml(source.name());
    std::string out;
    out += "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n";
    out += "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n";
    out += "<title>" + name + " - B-Minor</title>\n<style>\n";
    out += styleSheet;
    out += "</style>\n</head>\n<body>\n<header>\n<h1>" + name + "</h1>\n";
    out += std::string("<div class=\"summary") + (diagnostics.hasErrors() ? " bad" : "") + "\">" +
           summaryText(diagnostics) + "</div>\n</header>\n";

    out += "<div class=\"listing\">\n<pre class=\"lines\" aria-hidden=\"true\"><code>";
    std::size_t lines = visibleLineCount(source);
    for (std::size_t line = 1; line <= lines; ++line) {
        out += "<span id=\"L" + std::to_string(line) + "\">" + std::to_string(line) + "</span>";
    }
    out += "</code></pre>\n<pre class=\"code\"><code>";
    out += renderHtmlCode(source.text(), spans);
    out += "</code></pre>\n</div>\n";

    if (diagnostics.count() > 0) {
        out += std::string("<section class=\"diagnostics\">\n<h2>") +
               (diagnostics.hasErrors() ? "Errors" : "Warnings") + "</h2>\n<ol>\n";
        for (const Diagnostic& diagnostic : diagnostics.sortedByPosition()) {
            out += "<li><a href=\"#L" + std::to_string(diagnostic.location.line) + "\">" +
                   diagnostic.location.lineColumn() + "</a> " + std::string(diagnosticKindLabel(diagnostic.kind)) +
                   ": " + escapeHtml(diagnostic.message) + "</li>\n";
        }
        out += "</ol>\n</section>\n";
    }

    out += "<section class=\"legend\">\n<h2>Legend</h2>\n<div>";
    out += "<span class=\"kw\">keyword</span><span class=\"type\">type</span>"
           "<span class=\"fn\">function</span><span class=\"var\">variable</span>"
           "<span class=\"lit int\">integer</span><span class=\"lit str\">string</span>"
           "<span class=\"lit chr\">char</span><span class=\"lit bool\">boolean</span>"
           "<span class=\"op\">operator</span><span class=\"cmt\">comment</span>"
           "<span class=\"err\">error</span></div>\n</section>\n";
    out += "</body>\n</html>\n";
    return out;
}

}
