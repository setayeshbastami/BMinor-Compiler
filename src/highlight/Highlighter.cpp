#include "highlight/Highlighter.hpp"

#include "ast/AstVisitor.hpp"

#include <unordered_map>
#include <unordered_set>

namespace bminor {

namespace {

enum class NameKind { Function, Variable };

class RoleCollector final : public RecursiveAstVisitor {
public:
    std::unordered_map<std::size_t, HighlightClass> roles;

    void visitProgram(Program& node) override {
        scopes_.emplace_back();
        for (auto& declaration : node.declarations) {
            bool isFunction = dynamic_cast<FuncDecl*>(declaration.get()) != nullptr;
            declare(declaration->name, isFunction ? NameKind::Function : NameKind::Variable);
        }
        RecursiveAstVisitor::visitProgram(node);
        scopes_.pop_back();
    }

    void visitFuncDecl(FuncDecl& node) override {
        mark(node, HighlightClass::FunctionName);
        declare(node.name, NameKind::Function);
        walk(node.returnType.get());
        scopes_.emplace_back();
        for (auto& param : node.params) {
            walk(param.get());
        }
        walk(node.body.get());
        scopes_.pop_back();
    }

    void visitParam(Param& node) override {
        mark(node, HighlightClass::Variable);
        walk(node.declaredType.get());
        declare(node.name, NameKind::Variable);
    }

    void visitVarDecl(VarDecl& node) override {
        mark(node, HighlightClass::Variable);
        walk(node.declaredType.get());
        walk(node.initializer.get());
        declare(node.name, NameKind::Variable);
    }

    void visitBlock(BlockStmt& node) override {
        scopes_.emplace_back();
        RecursiveAstVisitor::visitBlock(node);
        scopes_.pop_back();
    }

    void visitArrayType(ArrayType& node) override {
        mark(node, HighlightClass::TypeName);
        RecursiveAstVisitor::visitArrayType(node);
    }

    void visitIdentifier(Identifier& node) override {
        mark(node, lookup(node.name) == NameKind::Function ? HighlightClass::FunctionName : HighlightClass::Variable);
    }

    void visitCall(CallExpr& node) override {
        if (node.callee) {
            mark(*node.callee, HighlightClass::FunctionName);
        }
        for (auto& argument : node.arguments) {
            walk(argument.get());
        }
    }

private:
    void mark(const Node& node, HighlightClass kind) { roles[node.location.offset] = kind; }

    void declare(const std::string& name, NameKind kind) {
        if (!scopes_.empty()) {
            scopes_.back()[name] = kind;
        }
    }

    NameKind lookup(const std::string& name) const {
        for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
            auto found = scope->find(name);
            if (found != scope->end()) {
                return found->second;
            }
        }
        return NameKind::Variable;
    }

    std::vector<std::unordered_map<std::string, NameKind>> scopes_;
};

HighlightClass lexicalClass(const Token& token) {
    switch (categoryOf(token.kind)) {
    case TokenCategory::Keyword: return HighlightClass::Keyword;
    case TokenCategory::TypeName: return HighlightClass::TypeName;
    case TokenCategory::Identifier: return HighlightClass::Variable;
    case TokenCategory::IntegerLiteral: return HighlightClass::Integer;
    case TokenCategory::BooleanLiteral: return HighlightClass::Boolean;
    case TokenCategory::CharLiteral: return HighlightClass::Char;
    case TokenCategory::StringLiteral: return HighlightClass::String;
    case TokenCategory::Operator: return HighlightClass::Operator;
    case TokenCategory::Delimiter: return HighlightClass::Punctuation;
    case TokenCategory::Comment: return HighlightClass::Comment;
    case TokenCategory::Invalid: return HighlightClass::Invalid;
    case TokenCategory::EndOfFile: return HighlightClass::Plain;
    }
    return HighlightClass::Plain;
}

}

std::string_view highlightClassName(HighlightClass kind) {
    switch (kind) {
    case HighlightClass::Plain: return "plain";
    case HighlightClass::Keyword: return "kw";
    case HighlightClass::TypeName: return "type";
    case HighlightClass::FunctionName: return "fn";
    case HighlightClass::Variable: return "var";
    case HighlightClass::Integer: return "int";
    case HighlightClass::String: return "str";
    case HighlightClass::Char: return "chr";
    case HighlightClass::Boolean: return "bool";
    case HighlightClass::Operator: return "op";
    case HighlightClass::Punctuation: return "punc";
    case HighlightClass::Comment: return "cmt";
    case HighlightClass::Invalid: return "bad";
    }
    return "plain";
}

std::vector<HighlightSpan> highlightTokens(const std::vector<Token>& tokens, Program* program,
                                           const DiagnosticEngine& diagnostics) {
    RoleCollector collector;
    if (program != nullptr) {
        program->accept(collector);
    }

    std::unordered_map<std::size_t, std::vector<std::string>> messagesAt;
    std::unordered_set<std::size_t> errorsAt;
    for (const Diagnostic& diagnostic : diagnostics.sortedByPosition()) {
        messagesAt[diagnostic.location.offset].push_back(std::string(diagnosticKindLabel(diagnostic.kind)) + ": " +
                                                         diagnostic.message);
        if (diagnostic.severity() == Severity::Error) {
            errorsAt.insert(diagnostic.location.offset);
        }
    }

    std::vector<HighlightSpan> spans;
    for (const Token& token : tokens) {
        if (token.is(TokenKind::EndOfFile)) {
            continue;
        }
        HighlightSpan span;
        span.offset = token.location.offset;
        span.length = token.length();
        span.kind = lexicalClass(token);
        auto role = collector.roles.find(token.location.offset);
        if (role != collector.roles.end() &&
            (token.is(TokenKind::Identifier) || token.is(TokenKind::KwArray))) {
            span.kind = role->second;
        }
        auto messages = messagesAt.find(token.location.offset);
        if (messages != messagesAt.end()) {
            span.messages = messages->second;
        }
        span.error = token.malformed || errorsAt.count(token.location.offset) > 0;
        spans.push_back(std::move(span));
    }
    return spans;
}

}
