#include "highlight/AnsiRenderer.hpp"

namespace bminor {

namespace {

constexpr std::string_view reset = "\x1b[0m";

void appendStyled(std::string& out, std::string_view text, std::string_view style) {
    if (style.empty()) {
        out += text;
        return;
    }
    std::string start = "\x1b[" + std::string(style) + "m";
    std::size_t lineStart = 0;
    while (lineStart <= text.size()) {
        std::size_t newline = text.find('\n', lineStart);
        std::string_view piece = text.substr(lineStart, newline == std::string_view::npos ? std::string_view::npos
                                                                                         : newline - lineStart);
        if (!piece.empty()) {
            out += start;
            out += piece;
            out += reset;
        }
        if (newline == std::string_view::npos) {
            break;
        }
        out += '\n';
        lineStart = newline + 1;
    }
}

}

std::string_view ansiStyle(HighlightClass kind, bool error) {
    if (error) {
        return "4;31";
    }
    switch (kind) {
    case HighlightClass::Keyword: return "34;1";
    case HighlightClass::TypeName: return "36";
    case HighlightClass::FunctionName: return "33";
    case HighlightClass::Integer:
    case HighlightClass::Boolean: return "38;5;208";
    case HighlightClass::String:
    case HighlightClass::Char: return "38;5;113";
    case HighlightClass::Operator: return "38;5;250";
    case HighlightClass::Comment: return "2;3;38;5;245";
    case HighlightClass::Invalid: return "4;31";
    case HighlightClass::Variable:
    case HighlightClass::Punctuation:
    case HighlightClass::Plain: return "";
    }
    return "";
}

std::string renderAnsi(std::string_view text, const std::vector<HighlightSpan>& spans) {
    std::string out;
    std::size_t position = 0;
    for (const HighlightSpan& span : spans) {
        if (span.offset < position || span.offset + span.length > text.size()) {
            continue;
        }
        out += text.substr(position, span.offset - position);
        appendStyled(out, text.substr(span.offset, span.length), ansiStyle(span.kind, span.error));
        position = span.offset + span.length;
    }
    out += text.substr(position);
    return out;
}

}
