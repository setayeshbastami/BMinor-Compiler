#pragma once

#include "ast/AstVisitor.hpp"
#include "common/Diagnostics.hpp"
#include "semantic/SymbolTable.hpp"

#include <cstddef>
#include <string>
#include <unordered_set>

namespace bminor {

class NameResolver : public AstVisitor {
public:
    NameResolver(SymbolTable& table, DiagnosticEngine& diagnostics);

    void resolve(Program& program);

    void visitProgram(Program& node) override;
    void visitVarDecl(VarDecl& node) override;
    void visitFuncDecl(FuncDecl& node) override;
    void visitParam(Param& node) override;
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
    void resolveStatements(BlockStmt& block);
    void resolveBranch(Stmt* branch, const std::string& label);
    bool atGlobalLevel() const;
    Symbol* declare(Symbol symbol, const Node& declaration);
    void compareWithOuter(const Symbol& symbol);
    void resolveUse(Identifier& use, bool isCall);
    void reportOnce(const Identifier& use, const std::string& message);
    static std::size_t endOf(const BlockStmt& block);
    static std::string describe(const Symbol& symbol);

    SymbolTable& table_;
    DiagnosticEngine& diagnostics_;
    std::unordered_set<std::string> reportedNames_;
};

}
