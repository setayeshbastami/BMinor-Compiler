#include "semantic/UsageChecker.hpp"

namespace bminor {

UsageChecker::UsageChecker(SymbolTable& table, DiagnosticEngine& diagnostics)
    : table_(table), diagnostics_(diagnostics) {}

void UsageChecker::check(Program& program, bool treeIsComplete) {
    report_ = treeIsComplete;
    program.accept(*this);
    if (report_) {
        reportUnused(table_.global());
    }
}

void UsageChecker::walk(Node* node) {
    if (node != nullptr) {
        node->accept(*this);
    }
}

bool UsageChecker::needsValueBeforeRead(const Symbol& symbol) {
    return symbol.kind == SymbolKind::Variable && !symbol.isGlobal() && symbol.type && symbol.type->isAtomic();
}

void UsageChecker::reportUnused(const Scope& scope) {
    for (const auto& symbol : scope.symbols) {
        if (symbol->kind == SymbolKind::Variable && !symbol->isUsed) {
            diagnostics_.report(DiagnosticKind::SemanticInfo, "unused-variable", symbol->location,
                                symbol->name.size(), "'" + symbol->name + "' is declared but never read");
        }
    }
    for (const auto& child : scope.children) {
        reportUnused(*child);
    }
}

void UsageChecker::markAssigned(Expr* target) {
    if (auto* name = dynamic_cast<Identifier*>(target)) {
        Symbol* symbol = table_.symbolFor(*name);
        if (symbol != nullptr && readTooEarly_.count(symbol) == 0) {
            symbol->isInitialized = true;
        }
        return;
    }
    if (auto* element = dynamic_cast<IndexExpr*>(target)) {
        walk(element->index.get());
        markAssigned(element->array.get());
        return;
    }
    walk(target);
}

void UsageChecker::visitProgram(Program& node) {
    for (auto& declaration : node.declarations) {
        walk(declaration.get());
    }
}

void UsageChecker::visitVarDecl(VarDecl& node) {
    walk(node.declaredType.get());
    walk(node.initializer.get());
}

void UsageChecker::visitFuncDecl(FuncDecl& node) {
    walk(node.body.get());
}

void UsageChecker::visitArrayType(ArrayType& node) {
    walk(node.size.get());
    walk(node.elementType.get());
}

void UsageChecker::visitBlock(BlockStmt& node) {
    for (auto& statement : node.statements) {
        walk(statement.get());
    }
}

void UsageChecker::visitDeclStmt(DeclStmt& node) {
    walk(node.declaration.get());
}

void UsageChecker::visitExprStmt(ExprStmt& node) {
    walk(node.expression.get());
}

void UsageChecker::visitIf(IfStmt& node) {
    walk(node.condition.get());
    walk(node.thenBranch.get());
    walk(node.elseBranch.get());
}

void UsageChecker::visitFor(ForStmt& node) {
    walk(node.init.get());
    walk(node.condition.get());
    walk(node.body.get());
    walk(node.step.get());
}

void UsageChecker::visitPrint(PrintStmt& node) {
    for (auto& value : node.values) {
        walk(value.get());
    }
}

void UsageChecker::visitReturn(ReturnStmt& node) {
    walk(node.value.get());
}

void UsageChecker::visitIdentifier(Identifier& node) {
    Symbol* symbol = table_.symbolFor(node);
    if (symbol == nullptr) {
        return;
    }
    symbol->isUsed = true;
    bool tooEarly = needsValueBeforeRead(*symbol) && !symbol->isInitialized;
    if (tooEarly && readTooEarly_.insert(symbol).second && report_) {
        diagnostics_.report(DiagnosticKind::SemanticWarning, "uninitialized-variable", node.location, node.name.size(),
                            "'" + node.name + "' is read before it is given a value");
    }
}

void UsageChecker::visitBinary(BinaryExpr& node) {
    walk(node.left.get());
    walk(node.right.get());
}

void UsageChecker::visitUnary(UnaryExpr& node) {
    walk(node.operand.get());
}

void UsageChecker::visitPostfix(PostfixExpr& node) {
    walk(node.operand.get());
}

void UsageChecker::visitAssign(AssignExpr& node) {
    walk(node.value.get());
    markAssigned(node.target.get());
}

void UsageChecker::visitCall(CallExpr& node) {
    if (node.callee) {
        if (Symbol* function = table_.symbolFor(*node.callee)) {
            function->isUsed = true;
        }
    }
    for (auto& argument : node.arguments) {
        walk(argument.get());
    }
}

void UsageChecker::visitIndex(IndexExpr& node) {
    walk(node.array.get());
    walk(node.index.get());
}

void UsageChecker::visitInitializerList(InitializerList& node) {
    for (auto& element : node.elements) {
        walk(element.get());
    }
}

}
