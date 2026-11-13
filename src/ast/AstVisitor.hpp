#pragma once

#include "ast/Ast.hpp"

namespace bminor {

class AstVisitor {
public:
    virtual ~AstVisitor() = default;

    virtual void visitProgram(Program&) {}
    virtual void visitVarDecl(VarDecl&) {}
    virtual void visitFuncDecl(FuncDecl&) {}
    virtual void visitParam(Param&) {}
    virtual void visitPrimitiveType(PrimitiveType&) {}
    virtual void visitArrayType(ArrayType&) {}
    virtual void visitBlock(BlockStmt&) {}
    virtual void visitDeclStmt(DeclStmt&) {}
    virtual void visitExprStmt(ExprStmt&) {}
    virtual void visitIf(IfStmt&) {}
    virtual void visitFor(ForStmt&) {}
    virtual void visitPrint(PrintStmt&) {}
    virtual void visitReturn(ReturnStmt&) {}
    virtual void visitIdentifier(Identifier&) {}
    virtual void visitIntegerLiteral(IntegerLiteral&) {}
    virtual void visitCharLiteral(CharLiteral&) {}
    virtual void visitStringLiteral(StringLiteral&) {}
    virtual void visitBooleanLiteral(BooleanLiteral&) {}
    virtual void visitBinary(BinaryExpr&) {}
    virtual void visitUnary(UnaryExpr&) {}
    virtual void visitPostfix(PostfixExpr&) {}
    virtual void visitAssign(AssignExpr&) {}
    virtual void visitCall(CallExpr&) {}
    virtual void visitIndex(IndexExpr&) {}
    virtual void visitInitializerList(InitializerList&) {}
};

class RecursiveAstVisitor : public AstVisitor {
public:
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
    void visitBinary(BinaryExpr& node) override;
    void visitUnary(UnaryExpr& node) override;
    void visitPostfix(PostfixExpr& node) override;
    void visitAssign(AssignExpr& node) override;
    void visitCall(CallExpr& node) override;
    void visitIndex(IndexExpr& node) override;
    void visitInitializerList(InitializerList& node) override;

protected:
    void walk(Node* node);
};

}
