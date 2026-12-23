#pragma once

#include "ast/AstVisitor.hpp"
#include "common/Diagnostics.hpp"
#include "semantic/SymbolTable.hpp"
#include "semantic/Type.hpp"

#include <cstddef>
#include <string>

namespace bminor {

class TypeChecker : public AstVisitor {
public:
    TypeChecker(const SymbolTable& table, DiagnosticEngine& diagnostics);

    void check(Program& program);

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
    void visitIntegerLiteral(IntegerLiteral& node) override;
    void visitCharLiteral(CharLiteral& node) override;
    void visitStringLiteral(StringLiteral& node) override;
    void visitBooleanLiteral(BooleanLiteral& node) override;
    void visitBinary(BinaryExpr& node) override;
    void visitUnary(UnaryExpr& node) override;
    void visitPostfix(PostfixExpr& node) override;
    void visitAssign(AssignExpr& node) override;
    void visitCall(CallExpr& node) override;
    void visitIndex(IndexExpr& node) override;
    void visitInitializerList(InitializerList& node) override;

private:
    void walk(Node* node);
    TypeRef typeOf(Expr* expression);
    void checkArguments(const CallExpr& call, const Type& function);
    void checkDeclaredType(TypeNode* node, const std::string& owner, bool needsSize);
    void checkInitializer(Expr& initializer, const TypeRef& expected, const std::string& owner);
    void checkCondition(Expr* condition, const std::string& statement);
    void checkMain(const Decl& declaration, const Type& type);
    void report(const SourceLocation& location, std::size_t length, const std::string& code,
                const std::string& message);
    void report(const Expr& expression, const std::string& code, const std::string& message);

    const SymbolTable& table_;
    DiagnosticEngine& diagnostics_;
    const FuncDecl* currentFunction_ = nullptr;
};

}
