#include "intellisense/Hover.hpp"

#include "ast/AstVisitor.hpp"

namespace bminor {

namespace {

const Token* wordAt(const std::vector<Token>& tokens, std::size_t offset) {
    for (const Token& token : tokens) {
        if (token.is(TokenKind::Identifier) && token.location.offset <= offset && offset <= token.endOffset()) {
            return &token;
        }
    }
    return nullptr;
}

class NameFinder : public RecursiveAstVisitor {
public:
    explicit NameFinder(std::size_t offset) : offset_(offset) {}

    const Node* found() const { return found_; }
    const FuncDecl* foundFunction() const { return function_; }

    void visitIdentifier(Identifier& node) override { compare(node); }

    void visitVarDecl(VarDecl& node) override {
        compare(node);
        RecursiveAstVisitor::visitVarDecl(node);
    }

    void visitParam(Param& node) override {
        compare(node);
        RecursiveAstVisitor::visitParam(node);
    }

    void visitFuncDecl(FuncDecl& node) override {
        if (compare(node)) {
            function_ = &node;
        }
        RecursiveAstVisitor::visitFuncDecl(node);
    }

private:
    bool compare(const Node& node) {
        if (node.location.offset != offset_) {
            return false;
        }
        found_ = &node;
        return true;
    }

    std::size_t offset_;
    const Node* found_ = nullptr;
    const FuncDecl* function_ = nullptr;
};

}

HoverResult hoverAt(const std::vector<Token>& tokens, Program& program, const SymbolTable& table, std::size_t offset) {
    HoverResult result;
    const Token* word = wordAt(tokens, offset);
    if (word == nullptr) {
        return result;
    }
    result.name = word->lexeme;
    NameFinder finder(word->location.offset);
    program.accept(finder);
    if (finder.found() == nullptr) {
        return result;
    }
    const Symbol* symbol = table.symbolFor(*finder.found());
    const FuncDecl* function = finder.foundFunction();
    bool rejected = symbol != nullptr && function != nullptr && !sameType(*functionTypeOf(*function), *symbol->type);
    if (!rejected) {
        result.symbol = symbol;
    }
    return result;
}

std::string signatureOf(const Symbol& symbol) {
    const auto* function = dynamic_cast<const FuncDecl*>(symbol.declaration);
    if (function == nullptr) {
        return "";
    }
    std::string text = symbol.name + ": function " + typeName(*symbol.type->returnType) + " (";
    for (std::size_t i = 0; i < function->params.size(); ++i) {
        text += i > 0 ? ", " : "";
        text += function->params[i]->name + ": " + typeName(*symbol.type->paramTypes[i]);
    }
    return text + ")";
}

}
