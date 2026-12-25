#pragma once

#include "common/SourceLocation.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

class AstVisitor;
struct Type;

class Node {
public:
    explicit Node(SourceLocation where) : location(std::move(where)) {}
    virtual ~Node() = default;
    Node(const Node&) = delete;
    Node& operator=(const Node&) = delete;

    virtual void accept(AstVisitor& visitor) = 0;
    virtual std::string_view nodeName() const = 0;

    SourceLocation location;
    std::shared_ptr<const Type> type;
};

class TypeNode : public Node {
public:
    using Node::Node;
};

class Expr : public Node {
public:
    using Node::Node;

    std::size_t length = 0;
};

class Stmt : public Node {
public:
    using Node::Node;
};

class Decl : public Node {
public:
    Decl(SourceLocation where, std::string declaredName) : Node(std::move(where)), name(std::move(declaredName)) {}

    std::string name;
};

enum class PrimitiveKind { Integer, Boolean, Char, String, Void };

enum class BinaryOp {
    Add,
    Subtract,
    Multiply,
    Divide,
    Modulo,
    Power,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    Equal,
    NotEqual,
    And,
    Or
};

enum class UnaryOp { Negate, Not };

enum class PostfixOp { Increment, Decrement };

std::string_view primitiveName(PrimitiveKind kind);
std::string_view operatorSpelling(BinaryOp op);
std::string_view operatorSpelling(UnaryOp op);
std::string_view operatorSpelling(PostfixOp op);

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;
using TypePtr = std::unique_ptr<TypeNode>;
using DeclPtr = std::unique_ptr<Decl>;

class PrimitiveType final : public TypeNode {
public:
    PrimitiveType(SourceLocation where, PrimitiveKind primitive) : TypeNode(std::move(where)), kind(primitive) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "PrimitiveType"; }

    PrimitiveKind kind;
};

class ArrayType final : public TypeNode {
public:
    using TypeNode::TypeNode;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "ArrayType"; }

    ExprPtr size;
    TypePtr elementType;
};

class Identifier final : public Expr {
public:
    Identifier(SourceLocation where, std::string identifier) : Expr(std::move(where)), name(std::move(identifier)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "Identifier"; }

    std::string name;
};

class IntegerLiteral final : public Expr {
public:
    IntegerLiteral(SourceLocation where, std::int64_t number) : Expr(std::move(where)), value(number) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "IntLiteral"; }

    std::int64_t value;
};

class CharLiteral final : public Expr {
public:
    CharLiteral(SourceLocation where, char character) : Expr(std::move(where)), value(character) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "CharLiteral"; }

    char value;
};

class StringLiteral final : public Expr {
public:
    StringLiteral(SourceLocation where, std::string text) : Expr(std::move(where)), value(std::move(text)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "StringLiteral"; }

    std::string value;
};

class BooleanLiteral final : public Expr {
public:
    BooleanLiteral(SourceLocation where, bool truth) : Expr(std::move(where)), value(truth) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "BooleanLiteral"; }

    bool value;
};

class BinaryExpr final : public Expr {
public:
    BinaryExpr(SourceLocation where, SourceLocation operatorAt, BinaryOp binaryOp, ExprPtr lhs, ExprPtr rhs)
        : Expr(std::move(where)), operatorLocation(std::move(operatorAt)), op(binaryOp), left(std::move(lhs)),
          right(std::move(rhs)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "BinaryExpr"; }

    SourceLocation operatorLocation;
    BinaryOp op;
    ExprPtr left;
    ExprPtr right;
};

class UnaryExpr final : public Expr {
public:
    UnaryExpr(SourceLocation where, UnaryOp unaryOp, ExprPtr inner)
        : Expr(std::move(where)), op(unaryOp), operand(std::move(inner)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "UnaryExpr"; }

    UnaryOp op;
    ExprPtr operand;
};

class PostfixExpr final : public Expr {
public:
    PostfixExpr(SourceLocation where, SourceLocation operatorAt, PostfixOp postfixOp, ExprPtr inner)
        : Expr(std::move(where)), operatorLocation(std::move(operatorAt)), op(postfixOp), operand(std::move(inner)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "PostfixExpr"; }

    SourceLocation operatorLocation;
    PostfixOp op;
    ExprPtr operand;
};

class AssignExpr final : public Expr {
public:
    AssignExpr(SourceLocation where, SourceLocation operatorAt, ExprPtr assignTarget, ExprPtr assignedValue)
        : Expr(std::move(where)), operatorLocation(std::move(operatorAt)), target(std::move(assignTarget)),
          value(std::move(assignedValue)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "AssignExpr"; }

    SourceLocation operatorLocation;
    ExprPtr target;
    ExprPtr value;
};

class CallExpr final : public Expr {
public:
    CallExpr(SourceLocation where, std::unique_ptr<Identifier> function)
        : Expr(std::move(where)), callee(std::move(function)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "CallExpr"; }

    std::unique_ptr<Identifier> callee;
    std::vector<ExprPtr> arguments;
};

class IndexExpr final : public Expr {
public:
    IndexExpr(SourceLocation where, SourceLocation operatorAt, ExprPtr indexed, ExprPtr position)
        : Expr(std::move(where)), operatorLocation(std::move(operatorAt)), array(std::move(indexed)),
          index(std::move(position)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "IndexExpr"; }

    SourceLocation operatorLocation;
    ExprPtr array;
    ExprPtr index;
};

class InitializerList final : public Expr {
public:
    using Expr::Expr;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "InitializerList"; }

    std::vector<ExprPtr> elements;
};

class BlockStmt final : public Stmt {
public:
    using Stmt::Stmt;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "Block"; }

    std::vector<StmtPtr> statements;
    SourceLocation endLocation;
};

class DeclStmt final : public Stmt {
public:
    DeclStmt(SourceLocation where, DeclPtr decl) : Stmt(std::move(where)), declaration(std::move(decl)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "DeclStmt"; }

    DeclPtr declaration;
};

class ExprStmt final : public Stmt {
public:
    ExprStmt(SourceLocation where, ExprPtr expr) : Stmt(std::move(where)), expression(std::move(expr)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "ExprStmt"; }

    ExprPtr expression;
};

class IfStmt final : public Stmt {
public:
    using Stmt::Stmt;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "IfStmt"; }

    ExprPtr condition;
    StmtPtr thenBranch;
    StmtPtr elseBranch;
};

class ForStmt final : public Stmt {
public:
    using Stmt::Stmt;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "ForStmt"; }

    ExprPtr init;
    ExprPtr condition;
    ExprPtr step;
    StmtPtr body;
};

class PrintStmt final : public Stmt {
public:
    using Stmt::Stmt;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "PrintStmt"; }

    std::vector<ExprPtr> values;
};

class ReturnStmt final : public Stmt {
public:
    using Stmt::Stmt;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "ReturnStmt"; }

    ExprPtr value;
};

class Param final : public Node {
public:
    Param(SourceLocation where, std::string paramName) : Node(std::move(where)), name(std::move(paramName)) {}
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "Param"; }

    std::string name;
    TypePtr declaredType;
};

class VarDecl final : public Decl {
public:
    using Decl::Decl;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "VarDecl"; }

    TypePtr declaredType;
    ExprPtr initializer;
    std::size_t recoveredAt = 0;
};

class FuncDecl final : public Decl {
public:
    using Decl::Decl;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "FuncDecl"; }
    bool isPrototype() const { return body == nullptr; }

    TypePtr returnType;
    std::vector<std::unique_ptr<Param>> params;
    std::unique_ptr<BlockStmt> body;
    bool hasBrokenHeader = false;
};

class Program final : public Node {
public:
    using Node::Node;
    void accept(AstVisitor& visitor) override;
    std::string_view nodeName() const override { return "Program"; }

    std::vector<DeclPtr> declarations;
};

std::string typeToString(const TypeNode& type);

}
