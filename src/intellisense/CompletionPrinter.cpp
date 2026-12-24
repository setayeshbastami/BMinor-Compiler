#include "intellisense/CompletionPrinter.hpp"

#include "common/Json.hpp"

#include <algorithm>
#include <ostream>

namespace bminor {

namespace {

std::string padded(const std::string& text, std::size_t width) {
    return text + std::string(width > text.size() ? width - text.size() : 0, ' ');
}

}

std::string describeContext(const CompletionContext& context) {
    switch (context.kind) {
    case ContextKind::Statement:
        return "statement";
    case ContextKind::Expression:
        return "expression";
    case ContextKind::Argument:
        return "argument " + std::to_string(context.expected.number + 1) + " of '" + context.expected.name + "'";
    case ContextKind::Type:
        return "type";
    case ContextKind::None:
        break;
    }
    return "none";
}

void printCompletion(std::ostream& out, const SourceLocation& cursor, const CompletionResult& result) {
    out << "cursor: " << cursor.toString() << '\n';
    out << "context: " << describeContext(result.context) << '\n';
    out << "prefix: '" << result.context.prefix << "'\n";
    if (result.expectedType) {
        out << "expected type: " << typeName(*result.expectedType) << '\n';
    }
    out << '\n';
    if (result.items.empty()) {
        out << "no suggestions\n";
        return;
    }
    std::size_t labelWidth = std::string("Label").size();
    std::size_t kindWidth = std::string("Kind").size();
    for (const CompletionItem& item : result.items) {
        labelWidth = std::max(labelWidth, item.label.size());
        kindWidth = std::max(kindWidth, item.kind.size());
    }
    out << padded("Label", labelWidth) << "  " << padded("Kind", kindWidth) << "  Detail\n";
    for (const CompletionItem& item : result.items) {
        out << padded(item.label, labelWidth) << "  " << padded(item.kind, kindWidth) << "  " << item.detail << '\n';
    }
}

std::string completionJson(const SourceLocation& cursor, const CompletionResult& result) {
    JsonWriter json;
    json.beginObject();
    json.key("file");
    json.string(cursor.fileName());
    json.key("line");
    json.number(cursor.line);
    json.key("column");
    json.number(cursor.column);
    json.key("context");
    json.string(describeContext(result.context));
    json.key("prefix");
    json.string(result.context.prefix);
    json.key("expected_type");
    if (result.expectedType) {
        json.string(typeName(*result.expectedType));
    } else {
        json.null();
    }
    json.key("items");
    json.beginArray();
    for (const CompletionItem& item : result.items) {
        json.beginObject();
        json.key("label");
        json.string(item.label);
        json.key("kind");
        json.string(item.kind);
        json.key("detail");
        json.string(item.detail);
        json.key("matches_expected_type");
        json.boolean(item.matchesExpected);
        json.endObject();
    }
    json.endArray();
    json.endObject();
    return json.text() + "\n";
}

}
