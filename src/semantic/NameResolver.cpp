#include "semantic/NameResolver.hpp"

namespace bminor {

NameResolver::NameResolver(SymbolTable& table, DiagnosticEngine& diagnostics)
    : table_(table), diagnostics_(diagnostics) {}

void NameResolver::resolve(Program& program) {
    program.accept(*this);
}

void NameResolver::walk(Node* node) {
    if (node != nullptr) {
        node->accept(*this);
    }
}

bool NameResolver::atGlobalLevel() const {
    return table_.current().kind == ScopeKind::Global;
}

std::size_t NameResolver::endOf(const BlockStmt& block) {
    return block.endLocation.offset + 1;
}

Symbol* NameResolver::declare(Symbol symbol, const Node& declaration) {
    if (const Symbol* existing = table_.lookupCurrent(symbol.name)) {
        diagnostics_.report(DiagnosticKind::SemanticError, "duplicate-declaration", declaration.location,
                            symbol.name.size(),
                            "'" + symbol.name + "' is already declared as a " +
                                std::string(symbolKindName(existing->kind)) + " at " +
                                existing->location.lineColumn());
        return nullptr;
    }
    compareWithOuter(symbol);
    Symbol& bound = table_.bind(std::move(symbol));
    table_.link(declaration, bound);
    return &bound;
}

std::string NameResolver::describe(const Symbol& symbol) {
    if (symbol.kind == SymbolKind::Variable && symbol.isGlobal()) {
        return "global variable";
    }
    return std::string(symbolKindName(symbol.kind));
}

void NameResolver::compareWithOuter(const Symbol& symbol) {
    const Symbol* outer = table_.lookup(symbol.name);
    if (outer == nullptr) {
        return;
    }
    bool visible = outer->kind == SymbolKind::Function || outer->location.offset < symbol.location.offset;
    if (!visible) {
        return;
    }
    bool bothFunctions = outer->kind == SymbolKind::Function && symbol.kind == SymbolKind::Function;
    bool comparable = bothFunctions && !outer->hasBrokenHeader() && !symbol.hasBrokenHeader();
    if (comparable && !sameType(*outer->type, *symbol.type)) {
        diagnostics_.report(DiagnosticKind::SemanticError, "conflicting-declaration", symbol.location,
                            symbol.name.size(),
                            "function '" + symbol.name + "' is declared here as " + typeName(*symbol.type) +
                                " but as " + typeName(*outer->type) + " at " + outer->location.lineColumn());
        return;
    }
    diagnostics_.report(DiagnosticKind::SemanticWarning, "shadowed-symbol", symbol.location, symbol.name.size(),
                        "'" + symbol.name + "' hides the " + describe(*outer) + " declared at " +
                            outer->location.lineColumn());
}

void NameResolver::reportOnce(const Identifier& use, const std::string& message) {
    if (!reportedNames_.insert(use.name).second) {
        return;
    }
    diagnostics_.report(DiagnosticKind::SemanticError, "undefined-symbol", use.location, use.name.size(), message);
}

void NameResolver::resolveUse(Identifier& use, bool isCall) {
    Symbol* symbol = table_.lookup(use.name);
    if (symbol == nullptr) {
        reportOnce(use, (isCall ? "function '" : "'") + use.name + "' is not declared");
        return;
    }
    bool declaredLater = symbol->kind == SymbolKind::Variable && symbol->isGlobal() &&
                         symbol->location.offset > use.location.offset;
    if (declaredLater) {
        symbol->isUsed = true;
        reportOnce(use, "'" + use.name + "' is used before its declaration at " + symbol->location.lineColumn());
        return;
    }
    symbol->references.push_back(use.location);
    table_.current().uses.push_back({use.location, symbol, isCall});
    table_.link(use, *symbol);
}

void NameResolver::resolveStatements(BlockStmt& block) {
    for (auto& statement : block.statements) {
        walk(statement.get());
    }
}

void NameResolver::resolveBranch(Stmt* branch, const std::string& label) {
    if (branch == nullptr) {
        return;
    }
    if (auto* block = dynamic_cast<BlockStmt*>(branch)) {
        table_.enterScope(ScopeKind::Block, label, block->location.offset);
        resolveStatements(*block);
        table_.exitScope(endOf(*block));
        return;
    }
    table_.enterScope(ScopeKind::Block, label, branch->location.offset);
    walk(branch);
    table_.exitScope(branch->location.offset);
}

void NameResolver::visitProgram(Program& node) {
    for (auto& declaration : node.declarations) {
        reportedNames_.clear();
        walk(declaration.get());
    }
}

void NameResolver::visitVarDecl(VarDecl& node) {
    walk(node.declaredType.get());
    walk(node.initializer.get());
    if (atGlobalLevel()) {
        return;
    }
    Symbol symbol;
    symbol.name = node.name;
    symbol.kind = SymbolKind::Variable;
    symbol.type = node.declaredType ? typeFromNode(*node.declaredType) : errorType();
    symbol.location = node.location;
    symbol.declaration = &node;
    symbol.isInitialized = node.initializer != nullptr;
    symbol.visibleFrom =
        node.initializer ? node.initializer->location.offset + node.initializer->length : node.recoveredAt;
    declare(std::move(symbol), node);
}

void NameResolver::visitFuncDecl(FuncDecl& node) {
    if (!atGlobalLevel()) {
        Symbol symbol;
        symbol.name = node.name;
        symbol.kind = SymbolKind::Function;
        symbol.type = functionTypeOf(node);
        symbol.location = node.location;
        symbol.declaration = &node;
        symbol.isDefined = !node.isPrototype();
        if (node.isPrototype()) {
            symbol.prototypeLocation = node.location;
        }
        declare(std::move(symbol), node);
    }
    if (node.isPrototype()) {
        return;
    }
    table_.enterScope(ScopeKind::Function, node.name, node.body->location.offset);
    for (auto& param : node.params) {
        walk(param.get());
    }
    resolveStatements(*node.body);
    table_.exitScope(endOf(*node.body));
}

void NameResolver::visitParam(Param& node) {
    Symbol symbol;
    symbol.name = node.name;
    symbol.kind = SymbolKind::Parameter;
    symbol.type = node.declaredType ? typeFromNode(*node.declaredType) : errorType();
    symbol.location = node.location;
    symbol.declaration = &node;
    symbol.isInitialized = true;
    declare(std::move(symbol), node);
}

void NameResolver::visitArrayType(ArrayType& node) {
    walk(node.size.get());
    walk(node.elementType.get());
}

void NameResolver::visitBlock(BlockStmt& node) {
    table_.enterScope(ScopeKind::Block, "block", node.location.offset);
    resolveStatements(node);
    table_.exitScope(endOf(node));
}

void NameResolver::visitDeclStmt(DeclStmt& node) {
    walk(node.declaration.get());
}

void NameResolver::visitExprStmt(ExprStmt& node) {
    walk(node.expression.get());
}

void NameResolver::visitIf(IfStmt& node) {
    walk(node.condition.get());
    resolveBranch(node.thenBranch.get(), "if-true branch");
    resolveBranch(node.elseBranch.get(), "else branch");
}

void NameResolver::visitFor(ForStmt& node) {
    walk(node.init.get());
    walk(node.condition.get());
    walk(node.step.get());
    resolveBranch(node.body.get(), "for body");
}

void NameResolver::visitPrint(PrintStmt& node) {
    for (auto& value : node.values) {
        walk(value.get());
    }
}

void NameResolver::visitReturn(ReturnStmt& node) {
    walk(node.value.get());
}

void NameResolver::visitBinary(BinaryExpr& node) {
    walk(node.left.get());
    walk(node.right.get());
}

void NameResolver::visitUnary(UnaryExpr& node) {
    walk(node.operand.get());
}

void NameResolver::visitPostfix(PostfixExpr& node) {
    walk(node.operand.get());
}

void NameResolver::visitAssign(AssignExpr& node) {
    walk(node.target.get());
    walk(node.value.get());
}

void NameResolver::visitIdentifier(Identifier& node) {
    resolveUse(node, false);
}

void NameResolver::visitCall(CallExpr& node) {
    if (node.callee) {
        resolveUse(*node.callee, true);
    }
    for (auto& argument : node.arguments) {
        walk(argument.get());
    }
}

void NameResolver::visitIndex(IndexExpr& node) {
    walk(node.array.get());
    walk(node.index.get());
}

void NameResolver::visitInitializerList(InitializerList& node) {
    for (auto& element : node.elements) {
        walk(element.get());
    }
}

}
