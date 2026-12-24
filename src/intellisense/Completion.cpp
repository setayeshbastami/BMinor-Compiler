#include "intellisense/Completion.hpp"

#include <algorithm>
#include <cctype>

namespace bminor {

namespace {

char lowered(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

const Symbol* findVisible(const std::vector<const Symbol*>& visible, const std::string& name) {
    for (const Symbol* symbol : visible) {
        if (symbol->name == name) {
            return symbol;
        }
    }
    return nullptr;
}

TypeRef argumentType(const Symbol& function, std::size_t index) {
    if (function.kind != SymbolKind::Function || index >= function.type->paramTypes.size()) {
        return nullptr;
    }
    return function.type->paramTypes[index];
}

TypeRef variableType(const Symbol& variable, std::size_t depth) {
    TypeRef type = variable.type;
    for (std::size_t i = 0; i < depth && type != nullptr; ++i) {
        type = type->elementType;
    }
    return type != nullptr && type->isAtomic() ? type : nullptr;
}

TypeRef returnTypeAt(const SymbolTable& table, std::size_t offset) {
    const Scope* scope = &table.innermostScopeAt(offset);
    while (scope != nullptr && scope->kind != ScopeKind::Function) {
        scope = scope->parent;
    }
    const Symbol* function = scope != nullptr ? table.global().find(scope->label) : nullptr;
    bool found = function != nullptr && function->kind == SymbolKind::Function;
    return found && function->type->returnType->isAtomic() ? function->type->returnType : nullptr;
}

TypeRef expectedTypeOf(const CompletionContext& context, const SymbolTable& table,
                       const std::vector<const Symbol*>& visible) {
    const Expectation& expected = context.expected;
    if (expected.source == Expectation::Source::KnownType) {
        return expected.type;
    }
    if (expected.source == Expectation::Source::Return) {
        return returnTypeAt(table, context.offset);
    }
    const Symbol* symbol = findVisible(visible, expected.name);
    if (symbol == nullptr) {
        return nullptr;
    }
    TypeRef type = expected.source == Expectation::Source::Argument ? argumentType(*symbol, expected.number)
                                                                    : variableType(*symbol, expected.number);
    return type != nullptr && !type->isError() ? type : nullptr;
}

const Type& valueTypeOf(const Symbol& symbol) {
    return symbol.kind == SymbolKind::Function ? *symbol.type->returnType : *symbol.type;
}

bool holdsElement(const Type& type, const Type& element) {
    return type.isArray() && (sameType(*type.elementType, element) || holdsElement(*type.elementType, element));
}

int rankOf(const Symbol& symbol, const CompletionContext& context, const TypeRef& expected) {
    const Type& type = valueTypeOf(symbol);
    if (context.kind == ContextKind::Statement) {
        return 0;
    }
    if (type.isVoid()) {
        return 3;
    }
    if (expected == nullptr || sameType(type, *expected)) {
        return 0;
    }
    return holdsElement(type, *expected) ? 1 : 2;
}

std::string kindLabel(SymbolKind kind) {
    std::string label(symbolKindName(kind));
    label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
    return label;
}

std::vector<CompletionItem> symbolItems(const std::vector<const Symbol*>& visible, const CompletionContext& context,
                                        const TypeRef& expected) {
    std::vector<const Symbol*> ranked = visible;
    std::stable_sort(ranked.begin(), ranked.end(), [&](const Symbol* left, const Symbol* right) {
        return rankOf(*left, context, expected) < rankOf(*right, context, expected);
    });
    std::vector<CompletionItem> items;
    for (const Symbol* symbol : ranked) {
        CompletionItem item;
        item.label = symbol->name;
        item.kind = kindLabel(symbol->kind);
        item.detail = typeName(*symbol->type);
        item.matchesExpected = expected != nullptr && sameType(valueTypeOf(*symbol), *expected);
        items.push_back(std::move(item));
    }
    return items;
}

std::vector<CompletionItem> typeItems(TypePlace place) {
    std::vector<CompletionItem> items;
    auto add = [&items](TokenKind kind, const std::string& detail) {
        CompletionItem item;
        item.label = std::string(tokenSpelling(kind));
        item.kind = "Type";
        item.detail = detail;
        items.push_back(std::move(item));
    };
    for (TokenKind kind : {TokenKind::KwInteger, TokenKind::KwBoolean, TokenKind::KwChar, TokenKind::KwString}) {
        add(kind, "simple type");
    }
    if (place == TypePlace::Return) {
        add(TokenKind::KwVoid, "no return value");
        return items;
    }
    add(TokenKind::KwArray, "array type");
    if (place == TypePlace::Declaration) {
        add(TokenKind::KwFunction, "function type");
    }
    return items;
}

std::vector<CompletionItem> filtered(const std::vector<CompletionItem>& items, const std::string& prefix) {
    std::vector<CompletionItem> exact;
    std::vector<CompletionItem> loose;
    for (const CompletionItem& item : items) {
        if (item.label.compare(0, prefix.size(), prefix) == 0) {
            exact.push_back(item);
        } else if (matchesLoosely(item.label, prefix)) {
            loose.push_back(item);
        }
    }
    return exact.empty() ? loose : exact;
}

}

bool matchesLoosely(std::string_view label, std::string_view typed) {
    std::size_t matched = 0;
    for (char c : label) {
        if (matched < typed.size() && lowered(c) == lowered(typed[matched])) {
            ++matched;
        }
    }
    return matched == typed.size();
}

CompletionResult completeAt(const std::vector<Token>& tokens, const SymbolTable& table, std::size_t offset) {
    CompletionResult result;
    result.context = completionContextAt(tokens, offset);
    if (result.context.kind == ContextKind::None) {
        return result;
    }
    if (result.context.kind == ContextKind::Type) {
        result.items = filtered(typeItems(result.context.typePlace), result.context.prefix);
        return result;
    }
    std::vector<const Symbol*> visible = table.visibleAt(offset - result.context.prefix.size());
    result.expectedType = expectedTypeOf(result.context, table, visible);
    result.items = filtered(symbolItems(visible, result.context, result.expectedType), result.context.prefix);
    return result;
}

}
