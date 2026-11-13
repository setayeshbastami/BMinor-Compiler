#include "ast/Ast.hpp"

#include "ast/AstVisitor.hpp"

namespace bminor {

std::string_view primitiveName(PrimitiveKind kind) {
    switch (kind) {
    case PrimitiveKind::Integer: return "integer";
    case PrimitiveKind::Boolean: return "boolean";
    case PrimitiveKind::Char: return "char";
    case PrimitiveKind::String: return "string";
    case PrimitiveKind::Void: return "void";
    }
    return "unknown";
}

std::string_view operatorSpelling(BinaryOp op) {
    switch (op) {
    case BinaryOp::Add: return "+";
    case BinaryOp::Subtract: return "-";
    case BinaryOp::Multiply: return "*";
    case BinaryOp::Divide: return "/";
    case BinaryOp::Modulo: return "%";
    case BinaryOp::Power: return "^";
    case BinaryOp::Less: return "<";
    case BinaryOp::LessEqual: return "<=";
    case BinaryOp::Greater: return ">";
    case BinaryOp::GreaterEqual: return ">=";
    case BinaryOp::Equal: return "==";
    case BinaryOp::NotEqual: return "!=";
    case BinaryOp::And: return "&&";
    case BinaryOp::Or: return "||";
    }
    return "?";
}

std::string_view operatorSpelling(UnaryOp op) {
    return op == UnaryOp::Negate ? "-" : "!";
}

std::string_view operatorSpelling(PostfixOp op) {
    return op == PostfixOp::Increment ? "++" : "--";
}

std::string typeToString(const TypeNode& type) {
    if (const auto* primitive = dynamic_cast<const PrimitiveType*>(&type)) {
        return std::string(primitiveName(primitive->kind));
    }
    if (const auto* array = dynamic_cast<const ArrayType*>(&type)) {
        std::string text = "array [";
        if (const auto* size = dynamic_cast<const IntegerLiteral*>(array->size.get())) {
            text += std::to_string(size->value);
        }
        text += "] ";
        text += array->elementType ? typeToString(*array->elementType) : std::string("?");
        return text;
    }
    return "?";
}

void PrimitiveType::accept(AstVisitor& visitor) { visitor.visitPrimitiveType(*this); }
void ArrayType::accept(AstVisitor& visitor) { visitor.visitArrayType(*this); }
void Identifier::accept(AstVisitor& visitor) { visitor.visitIdentifier(*this); }
void IntegerLiteral::accept(AstVisitor& visitor) { visitor.visitIntegerLiteral(*this); }
void CharLiteral::accept(AstVisitor& visitor) { visitor.visitCharLiteral(*this); }
void StringLiteral::accept(AstVisitor& visitor) { visitor.visitStringLiteral(*this); }
void BooleanLiteral::accept(AstVisitor& visitor) { visitor.visitBooleanLiteral(*this); }
void BinaryExpr::accept(AstVisitor& visitor) { visitor.visitBinary(*this); }
void UnaryExpr::accept(AstVisitor& visitor) { visitor.visitUnary(*this); }
void PostfixExpr::accept(AstVisitor& visitor) { visitor.visitPostfix(*this); }
void AssignExpr::accept(AstVisitor& visitor) { visitor.visitAssign(*this); }
void CallExpr::accept(AstVisitor& visitor) { visitor.visitCall(*this); }
void IndexExpr::accept(AstVisitor& visitor) { visitor.visitIndex(*this); }
void InitializerList::accept(AstVisitor& visitor) { visitor.visitInitializerList(*this); }
void BlockStmt::accept(AstVisitor& visitor) { visitor.visitBlock(*this); }
void DeclStmt::accept(AstVisitor& visitor) { visitor.visitDeclStmt(*this); }
void ExprStmt::accept(AstVisitor& visitor) { visitor.visitExprStmt(*this); }
void IfStmt::accept(AstVisitor& visitor) { visitor.visitIf(*this); }
void ForStmt::accept(AstVisitor& visitor) { visitor.visitFor(*this); }
void PrintStmt::accept(AstVisitor& visitor) { visitor.visitPrint(*this); }
void ReturnStmt::accept(AstVisitor& visitor) { visitor.visitReturn(*this); }
void Param::accept(AstVisitor& visitor) { visitor.visitParam(*this); }
void VarDecl::accept(AstVisitor& visitor) { visitor.visitVarDecl(*this); }
void FuncDecl::accept(AstVisitor& visitor) { visitor.visitFuncDecl(*this); }
void Program::accept(AstVisitor& visitor) { visitor.visitProgram(*this); }

void RecursiveAstVisitor::walk(Node* node) {
    if (node != nullptr) {
        node->accept(*this);
    }
}

void RecursiveAstVisitor::visitProgram(Program& node) {
    for (auto& declaration : node.declarations) {
        walk(declaration.get());
    }
}

void RecursiveAstVisitor::visitVarDecl(VarDecl& node) {
    walk(node.declaredType.get());
    walk(node.initializer.get());
}

void RecursiveAstVisitor::visitFuncDecl(FuncDecl& node) {
    walk(node.returnType.get());
    for (auto& param : node.params) {
        walk(param.get());
    }
    walk(node.body.get());
}

void RecursiveAstVisitor::visitParam(Param& node) {
    walk(node.declaredType.get());
}

void RecursiveAstVisitor::visitArrayType(ArrayType& node) {
    walk(node.size.get());
    walk(node.elementType.get());
}

void RecursiveAstVisitor::visitBlock(BlockStmt& node) {
    for (auto& statement : node.statements) {
        walk(statement.get());
    }
}

void RecursiveAstVisitor::visitDeclStmt(DeclStmt& node) {
    walk(node.declaration.get());
}

void RecursiveAstVisitor::visitExprStmt(ExprStmt& node) {
    walk(node.expression.get());
}

void RecursiveAstVisitor::visitIf(IfStmt& node) {
    walk(node.condition.get());
    walk(node.thenBranch.get());
    walk(node.elseBranch.get());
}

void RecursiveAstVisitor::visitFor(ForStmt& node) {
    walk(node.init.get());
    walk(node.condition.get());
    walk(node.step.get());
    walk(node.body.get());
}

void RecursiveAstVisitor::visitPrint(PrintStmt& node) {
    for (auto& value : node.values) {
        walk(value.get());
    }
}

void RecursiveAstVisitor::visitReturn(ReturnStmt& node) {
    walk(node.value.get());
}

void RecursiveAstVisitor::visitBinary(BinaryExpr& node) {
    walk(node.left.get());
    walk(node.right.get());
}

void RecursiveAstVisitor::visitUnary(UnaryExpr& node) {
    walk(node.operand.get());
}

void RecursiveAstVisitor::visitPostfix(PostfixExpr& node) {
    walk(node.operand.get());
}

void RecursiveAstVisitor::visitAssign(AssignExpr& node) {
    walk(node.target.get());
    walk(node.value.get());
}

void RecursiveAstVisitor::visitCall(CallExpr& node) {
    walk(node.callee.get());
    for (auto& argument : node.arguments) {
        walk(argument.get());
    }
}

void RecursiveAstVisitor::visitIndex(IndexExpr& node) {
    walk(node.array.get());
    walk(node.index.get());
}

void RecursiveAstVisitor::visitInitializerList(InitializerList& node) {
    for (auto& element : node.elements) {
        walk(element.get());
    }
}

}
