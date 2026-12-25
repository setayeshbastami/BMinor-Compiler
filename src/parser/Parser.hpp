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

    static constexpr std::size_t maxNesting = 500;

private:
    struct ParseFailure {};

    class NestingGuard {
    public:
        explicit NestingGuard(Parser& parser);
        ~NestingGuard();
        NestingGuard(const NestingGuard&) = delete;
        NestingGuard& operator=(const NestingGuard&) = delete;

    private:
        Parser& parser_;
    };

    const Token& current() const { return tokens_[position_]; }
    const Token& peekToken(std::size_t ahead) const;
    bool check(TokenKind kind) const { return current().kind == kind; }
    bool followsLexicalError(const Token& token) const;
    bool atDeclarationStart() const;
    bool atDeclarationBoundary() const;
    const Token& advance();
    void skipToken();
    bool accept(TokenKind kind);
    const Token& expect(TokenKind kind, std::string_view context);
    void reportError(const Token& at, const std::string& code, const std::string& message);
    [[noreturn]] void fail(const Token& at, const std::string& code, const std::string& message);
    void synchronizeStatement();
    void synchronizeDeclaration();
    void recoverInsideHeader(std::size_t semicolonsAllowed);
    void recoverVariable(VarDecl& variable, bool topLevel);
    void recoverReturnType(FuncDecl& function);
    void keepParameterNames(FuncDecl& function, std::size_t headerStart);
    void checkChainLength(std::size_t length);
    template <typename Expression>
    std::unique_ptr<Expression> measured(std::unique_ptr<Expression> expression) const;

    DeclPtr parseDeclaration(bool topLevel);
    std::unique_ptr<FuncDecl> parseFunctionRest(const Token& nameToken, bool topLevel);
    std::unique_ptr<VarDecl> parseVariableRest(const Token& nameToken, bool topLevel);
    std::unique_ptr<Param> parseParam();
    TypePtr parseType();
    ExprPtr parseInitializer();

    StmtPtr parseStatement();
    StmtPtr parseStatementOrRecover();
    std::unique_ptr<BlockStmt> parseBlock();
    StmtPtr parseExpressionStatement();
    StmtPtr parseIf();
    StmtPtr parseFor();
    StmtPtr parsePrint();
    StmtPtr parseReturn();
    StmtPtr parseWhile();

    ExprPtr parseExpression();
    ExprPtr parseAssignment();
    ExprPtr parseLogicalOr();
    ExprPtr parseLogicalAnd();
    ExprPtr parseEquality();
    ExprPtr parseRelational();
    ExprPtr parseAdditive();
    ExprPtr parseTerm();
    ExprPtr parsePower();
    ExprPtr parseUnary();
    ExprPtr parsePostfix();
    ExprPtr parsePrimary();
    std::vector<ExprPtr> parseExpressionList();
    using OperandParser = ExprPtr (Parser::*)();
    ExprPtr parseLeftAssociative(OperandParser operand,
                                 std::initializer_list<std::pair<TokenKind, BinaryOp>> operators);
    std::optional<BinaryOp> currentBinaryOp(std::initializer_list<std::pair<TokenKind, BinaryOp>> operators) const;

    std::vector<Token> tokens_;
    std::vector<bool> followsLexicalError_;
    DiagnosticEngine& diagnostics_;
    std::size_t position_ = 0;
    std::size_t depth_ = 0;
    bool panicking_ = false;
    std::vector<std::size_t> errorTokenOffsets_;
};

bool isAssignable(const Expr& expression);

}
