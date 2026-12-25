#pragma once

#include "ast/AstVisitor.hpp"
#include "common/Diagnostics.hpp"
#include "semantic/SymbolTable.hpp"

#include <unordered_set>

namespace bminor {

class UsageChecker : public AstVisitor {
public:
    UsageChecker(SymbolTable& table, DiagnosticEngine& diagnostics);

    void check(Program& program, bool treeIsComplete);

    void visitProgram(Program& node) override;
    void visitVarDecl(VarDecl& node) override;
    void visitFuncDecl(FuncDecl& node) override;
    void visitArrayType(ArrayType& node) override;
    void visitBlock(BlockStmt& node) override;
    void visitDeclStmt(DeclStmt& node) override;
    void visitExprStmt(ExprStmt& node) override;
    void visitIf(IfStmt& node) override;
    void visitFor(ForStmt& node) override;
    void visitPrint(PrintStmt& node) override;
    void visitReturn(ReturnStmt& node) override;
    void visitIdentifier(Identifier& node) override;
    void visitBinary(BinaryExpr& node) override;
    void visitUnary(UnaryExpr& node) override;
    void visitPostfix(PostfixExpr& node) override;
    void visitAssign(AssignExpr& node) override;
    void visitCall(CallExpr& node) override;
    void visitIndex(IndexExpr& node) override;
    void visitInitializerList(InitializerList& node) override;

private:
    void walk(Node* node);
    void markAssigned(Expr* target);
    void reportUnused(const Scope& scope);
    static bool needsValueBeforeRead(const Symbol& symbol);

    SymbolTable& table_;
    DiagnosticEngine& diagnostics_;
    std::unordered_set<const Symbol*> readTooEarly_;
    bool report_ = true;
};

}
