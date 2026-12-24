#include "framework/TestFramework.hpp"
#include "highlight/AnsiRenderer.hpp"
#include "highlight/Highlighter.hpp"
#include "highlight/HtmlRenderer.hpp"
#include "intellisense/Completion.hpp"
#include "intellisense/Hover.hpp"
#include "semantic/Analyzer.hpp"
#include "support/ParseHelpers.hpp"
#include "support/TextHelpers.hpp"

#include <iterator>
#include <random>

using namespace bminor;

namespace {

const char* const pieces[] = {
    "x", "y", "f", "a", "n", "count", ":", ";", ",", "(", ")", "[", "]", "{", "}", "=", "==", "+", "-", "*",
    "/", "%", "^", "++", "--", "!", "<", "<=", ">", ">=", "!=", "&&", "||", "&", "|", "0", "42",
    "99999999999999999999", "'c'", "'\\n'", "''", "'ab'", "\"s\"", "\"esc \\\" q\"", "\"open", "true", "false",
    "integer", "boolean", "char", "string", "void", "array", "function", "if", "else", "for", "while", "print",
    "return", "@", "#", "/* c */", "/* open", "// d\n", "\n", "\t", " ", "\r\n", "\xC3\xA9"};

const char* const program =
    "sum: function integer (a: array [] integer, n: integer) = {\n"
    "    total: integer = 0;\n"
    "    i: integer;\n"
    "    for (i = 0; i < n; i++) {\n"
    "        if (a[i] > 0 && !(a[i] == 3)) total = total + a[i] ^ 2; else total--;\n"
    "    }\n"
    "    print \"total \", total, '\\n';\n"
    "    return total;\n"
    "}\n"
    "grid: array [2] array [2] boolean = {{true, false}, {false, true}};\n";

bool printableSource(const std::string& text) {
    return escapeHtml(text).find("&#xFFFD;") == std::string::npos;
}

std::string preview(const std::string& text) {
    return bmtest::show(text.substr(0, 160));
}

std::string checkInvariants(const std::string& text) {
    bmtest::ParseResult first = bmtest::parseText(text);
    std::unique_ptr<SymbolTable> table = analyzeProgram(*first.program, first.diagnostics);
    const std::vector<Token>& tokens = first.tokens;
    if (tokens.empty() || !tokens.back().is(TokenKind::EndOfFile)) {
        return "token list does not end with EOF for " + preview(text);
    }
    std::size_t previousEnd = 0;
    for (const Token& token : tokens) {
        if (token.location.offset < previousEnd || token.endOffset() > text.size()) {
            return "tokens overlap or run past the end for " + preview(text);
        }
        for (std::size_t i = previousEnd; i < token.location.offset; ++i) {
            if (text[i] != ' ' && text[i] != '\t' && text[i] != '\n' && text[i] != '\r') {
                return "a gap between tokens holds a non blank character for " + preview(text);
            }
        }
        if (token.location.line < 1 || token.location.column < 1) {
            return "token location is not positive for " + preview(text);
        }
        previousEnd = token.endOffset();
    }
    for (const Diagnostic& diagnostic : first.diagnostics.diagnostics()) {
        if (diagnostic.location.offset > text.size() || diagnostic.location.line < 1 ||
            diagnostic.location.column < 1 ||
            static_cast<std::size_t>(diagnostic.location.line) > first.source->lineCount()) {
            return "diagnostic location is outside the file for " + preview(text);
        }
    }

    for (std::size_t offset : {std::size_t{0}, text.size() / 3, text.size() / 2, text.size()}) {
        CompletionResult completion = completeAt(tokens, *table, offset);
        std::vector<const Symbol*> visible = table->visibleAt(offset - completion.context.prefix.size());
        if (completion.context.kind != ContextKind::Type && completion.items.size() > visible.size()) {
            return "completion offers names that are not visible for " + preview(text);
        }
    }

    for (const Token& token : tokens) {
        HoverResult hover = hoverAt(tokens, *first.program, *table, token.location.offset);
        if (hover.symbol == nullptr) {
            continue;
        }
        if (hover.symbol->name != hover.name) {
            return "hover shows a symbol with another name for " + preview(text);
        }
        if (hover.symbol->kind == SymbolKind::Function && signatureOf(*hover.symbol).empty()) {
            return "hover shows a function without a signature for " + preview(text);
        }
    }

    std::vector<HighlightSpan> spans = highlightTokens(tokens, first.program.get(), first.diagnostics);
    if (bmtest::stripAnsi(renderAnsi(text, spans)) != text) {
        return "ANSI output does not keep the source for " + preview(text);
    }
    std::string page = renderHtmlPage(*first.source, spans, first.diagnostics);
    if (!bmtest::isValidUtf8(page)) {
        return "HTML page is not valid UTF-8 for " + preview(text);
    }
    if (page.find("<script") != std::string::npos) {
        return "HTML page has a script tag for " + preview(text);
    }
    if (printableSource(text) && bmtest::stripTagsAndUnescape(renderHtmlCode(text, spans)) != text) {
        return "HTML code does not keep the source for " + preview(text);
    }

    bmtest::ParseResult second = bmtest::parseText(text);
    analyzeProgram(*second.program, second.diagnostics);
    if (second.errors() != first.errors() || second.ast() != first.ast()) {
        return "two runs gave different results for " + preview(text);
    }
    return "";
}

std::string randomTokens(std::mt19937& random) {
    std::uniform_int_distribution<std::size_t> length(0, 400);
    std::uniform_int_distribution<std::size_t> pick(0, std::size(pieces) - 1);
    std::uniform_int_distribution<int> spacing(0, 2);
    std::string text;
    std::size_t count = length(random);
    for (std::size_t i = 0; i < count; ++i) {
        text += pieces[pick(random)];
        if (spacing(random) != 0) {
            text += ' ';
        }
    }
    return text;
}

std::string mutatedProgram(std::mt19937& random) {
    std::string text = program;
    std::uniform_int_distribution<int> edits(1, 12);
    std::uniform_int_distribution<int> action(0, 2);
    std::uniform_int_distribution<std::size_t> pick(0, std::size(pieces) - 1);
    int count = edits(random);
    for (int i = 0; i < count && !text.empty(); ++i) {
        std::uniform_int_distribution<std::size_t> position(0, text.size() - 1);
        std::size_t at = position(random);
        switch (action(random)) {
        case 0:
            text.erase(at, 1);
            break;
        case 1:
            text.insert(at, pieces[pick(random)]);
            break;
        default:
            text.replace(at, 1, pieces[pick(random)]);
            break;
        }
    }
    return text;
}

std::string randomBytes(std::mt19937& random) {
    std::uniform_int_distribution<std::size_t> length(0, 300);
    std::uniform_int_distribution<int> byte(0, 255);
    std::uniform_int_distribution<int> printable(32, 126);
    std::uniform_int_distribution<int> mode(0, 3);
    std::string text;
    std::size_t count = length(random);
    for (std::size_t i = 0; i < count; ++i) {
        int value = mode(random) == 0 ? byte(random) : printable(random);
        text += static_cast<char>(static_cast<unsigned char>(value));
    }
    return text;
}

}

TEST_CASE("robustness", "random token sequences") {
    std::mt19937 random(20261114u);
    for (int i = 0; i < 250; ++i) {
        CHECK_EQ(checkInvariants(randomTokens(random)), "");
    }
}

TEST_CASE("robustness", "programs with random edits") {
    std::mt19937 random(1403u);
    for (int i = 0; i < 250; ++i) {
        CHECK_EQ(checkInvariants(mutatedProgram(random)), "");
    }
}

TEST_CASE("robustness", "random bytes") {
    std::mt19937 random(7u);
    for (int i = 0; i < 150; ++i) {
        CHECK_EQ(checkInvariants(randomBytes(random)), "");
    }
}

TEST_CASE("robustness", "the unedited program is valid") {
    auto result = bmtest::parseText(program);
    analyzeProgram(*result.program, result.diagnostics);
    CHECK_FALSE(result.diagnostics.hasErrors());
    CHECK_EQ(checkInvariants(program), "");
}
