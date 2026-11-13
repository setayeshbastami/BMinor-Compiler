#pragma once

#include "ast/Ast.hpp"
#include "common/Diagnostics.hpp"
#include "lexer/Token.hpp"

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bminor {

class Parser {
public:
    Parser(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics);

    std::unique_ptr<Program> parseProgram();
    const std::vector<std::size_t>& errorTokenOffsets() const { return errorTokenOffsets_; }

private:
    struct ParseFailure {};

    const Token& current() const { return tokens_[position_]; }
    const Token& peekToken(std::size_t ahead) const;
    bool check(TokenKind kind) const { return current().kind == kind; }
    const Token& advance();
    bool accept(TokenKind kind);
    const Token& expect(TokenKind kind, std::string_view context);
    void reportError(const Token& at, const std::string& message);
    [[noreturn]] void fail(const Token& at, const std::string& message);

    DeclPtr parseDeclaration(bool topLevel);
    std::unique_ptr<FuncDecl> parseFunctionRest(const Token& nameToken, bool topLevel);
    std::unique_ptr<VarDecl> parseVariableRest(const Token& nameToken);
    std::unique_ptr<Param> parseParam();
    TypePtr parseType();
    ExprPtr parseInitializer();

    StmtPtr parseStatement();
    std::unique_ptr<BlockStmt> parseBlock();
    StmtPtr parseExpressionStatement();
    StmtPtr parseIf();
    StmtPtr parseFor();
    StmtPtr parsePrint();
    StmtPtr parseReturn();

    ExprPtr parseExpression();
    ExprPtr parseAssignment();
    ExprPtr parseLogical();
    ExprPtr parseComparison();
    ExprPtr parseAdditive();
    ExprPtr parseTerm();
    ExprPtr parsePower();
    ExprPtr parseUnary();
    ExprPtr parseIncrement();
    ExprPtr parsePostfix();
    ExprPtr parsePrimary();
    std::vector<ExprPtr> parseExpressionList();
    std::optional<BinaryOp> currentBinaryOp(std::initializer_list<std::pair<TokenKind, BinaryOp>> operators) const;

    std::vector<Token> tokens_;
    DiagnosticEngine& diagnostics_;
    std::size_t position_ = 0;
    bool panicking_ = false;
    std::vector<std::size_t> errorTokenOffsets_;
};

bool isAssignable(const Expr& expression);

}
