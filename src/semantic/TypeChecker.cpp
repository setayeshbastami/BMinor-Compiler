#include "semantic/TypeChecker.hpp"

namespace bminor {

namespace {

bool isInteger(const Type& type) {
    return type.kind == TypeKind::Integer;
}

bool isBoolean(const Type& type) {
    return type.kind == TypeKind::Boolean;
}

bool holdsVoid(const Type& type) {
    return type.isArray() ? holdsVoid(*type.elementType) : type.isVoid();
}

TypeRef valueType(const TypeRef& type) {
    return holdsVoid(*type) ? errorType() : type;
}

bool isVariable(const Expr& expression) {
    return dynamic_cast<const Identifier*>(&expression) != nullptr ||
           dynamic_cast<const IndexExpr*>(&expression) != nullptr;
}

std::string describeTarget(const Expr& target) {
    if (const auto* name = dynamic_cast<const Identifier*>(&target)) {
        return "'" + name->name + "'";
    }
    return "an array element";
}

enum class OperatorGroup { Arithmetic, Ordering, Equality, Logical };

OperatorGroup groupOf(BinaryOp op) {
    switch (op) {
    case BinaryOp::Add:
    case BinaryOp::Subtract:
    case BinaryOp::Multiply:
    case BinaryOp::Divide:
    case BinaryOp::Modulo:
    case BinaryOp::Power:
        return OperatorGroup::Arithmetic;
    case BinaryOp::Less:
    case BinaryOp::LessEqual:
    case BinaryOp::Greater:
    case BinaryOp::GreaterEqual:
        return OperatorGroup::Ordering;
    case BinaryOp::Equal:
    case BinaryOp::NotEqual:
        return OperatorGroup::Equality;
    case BinaryOp::And:
    case BinaryOp::Or:
        break;
    }
    return OperatorGroup::Logical;
}

}

TypeChecker::TypeChecker(const SymbolTable& table, DiagnosticEngine& diagnostics)
    : table_(table), diagnostics_(diagnostics) {}

void TypeChecker::check(Program& program) {
    program.accept(*this);
}

void TypeChecker::walk(Node* node) {
    if (node != nullptr) {
        node->accept(*this);
    }
}

TypeRef TypeChecker::typeOf(Expr* expression) {
    if (expression == nullptr) {
        return errorType();
    }
    expression->accept(*this);
    if (!expression->type) {
        expression->type = errorType();
    }
    return expression->type;
}

void TypeChecker::report(const SourceLocation& location, std::size_t length, const std::string& code,
                         const std::string& message) {
    diagnostics_.report(DiagnosticKind::SemanticError, code, location, length, message);
}

void TypeChecker::report(const Expr& expression, const std::string& code, const std::string& message) {
    report(expression.location, expression.length, code, message);
}

void TypeChecker::visitProgram(Program& node) {
    for (auto& declaration : node.declarations) {
        walk(declaration.get());
    }
}

void TypeChecker::visitVarDecl(VarDecl& node) {
    node.type = node.declaredType ? typeFromNode(*node.declaredType) : errorType();
    typeOf(node.initializer.get());
}

void TypeChecker::visitFuncDecl(FuncDecl& node) {
    node.type = functionTypeOf(node);
    walk(node.body.get());
}

void TypeChecker::visitBlock(BlockStmt& node) {
    for (auto& statement : node.statements) {
        walk(statement.get());
    }
}

void TypeChecker::visitDeclStmt(DeclStmt& node) {
    walk(node.declaration.get());
}

void TypeChecker::visitExprStmt(ExprStmt& node) {
    typeOf(node.expression.get());
}

void TypeChecker::visitIf(IfStmt& node) {
    typeOf(node.condition.get());
    walk(node.thenBranch.get());
    walk(node.elseBranch.get());
}

void TypeChecker::visitFor(ForStmt& node) {
    typeOf(node.init.get());
    typeOf(node.condition.get());
    typeOf(node.step.get());
    walk(node.body.get());
}

void TypeChecker::visitPrint(PrintStmt& node) {
    for (auto& value : node.values) {
        typeOf(value.get());
    }
}

void TypeChecker::visitReturn(ReturnStmt& node) {
    typeOf(node.value.get());
}

void TypeChecker::visitIntegerLiteral(IntegerLiteral& node) {
    node.type = integerType();
}

void TypeChecker::visitCharLiteral(CharLiteral& node) {
    node.type = charType();
}

void TypeChecker::visitStringLiteral(StringLiteral& node) {
    node.type = stringType();
}

void TypeChecker::visitBooleanLiteral(BooleanLiteral& node) {
    node.type = booleanType();
}

void TypeChecker::visitIdentifier(Identifier& node) {
    node.type = errorType();
    const Symbol* symbol = table_.symbolFor(node);
    if (symbol == nullptr) {
        return;
    }
    if (symbol->kind == SymbolKind::Function) {
        report(node, "function-as-value", "'" + node.name + "' is a function and can only be called");
        return;
    }
    node.type = valueType(symbol->type);
}

void TypeChecker::visitBinary(BinaryExpr& node) {
    TypeRef left = typeOf(node.left.get());
    TypeRef right = typeOf(node.right.get());
    node.type = errorType();
    if (left->isError() || right->isError()) {
        return;
    }

    OperatorGroup group = groupOf(node.op);
    bool accepted = false;
    std::string needed;
    switch (group) {
    case OperatorGroup::Arithmetic:
    case OperatorGroup::Ordering:
        accepted = isInteger(*left) && isInteger(*right);
        needed = "two integer values";
        break;
    case OperatorGroup::Logical:
        accepted = isBoolean(*left) && isBoolean(*right);
        needed = "two boolean values";
        break;
    case OperatorGroup::Equality:
        accepted = left->isAtomic() && sameType(*left, *right);
        needed = "two values of the same type which is not void or an array";
        break;
    }
    if (!accepted) {
        std::string spelling(operatorSpelling(node.op));
        report(node.operatorLocation, spelling.size(), "invalid-operand-type",
               "operator '" + spelling + "' needs " + needed + " but got " + typeName(*left) + " and " +
                   typeName(*right));
        return;
    }
    node.type = group == OperatorGroup::Arithmetic ? integerType() : booleanType();
}

void TypeChecker::visitUnary(UnaryExpr& node) {
    TypeRef operand = typeOf(node.operand.get());
    TypeRef needed = node.op == UnaryOp::Negate ? integerType() : booleanType();
    node.type = errorType();
    if (operand->isError()) {
        return;
    }
    if (!sameType(*operand, *needed)) {
        std::string spelling(operatorSpelling(node.op));
        report(node.location, spelling.size(), "invalid-operand-type",
               "operator '" + spelling + "' needs a value of type " + typeName(*needed) + " but got " +
                   typeName(*operand));
        return;
    }
    node.type = needed;
}

void TypeChecker::visitPostfix(PostfixExpr& node) {
    TypeRef operand = typeOf(node.operand.get());
    node.type = errorType();
    if (operand->isError() || !node.operand || !isVariable(*node.operand)) {
        return;
    }
    if (!isInteger(*operand)) {
        std::string spelling(operatorSpelling(node.op));
        report(node.operatorLocation, spelling.size(), "invalid-operand-type",
               "operator '" + spelling + "' needs a variable of type integer but got " + typeName(*operand));
        return;
    }
    node.type = integerType();
}

void TypeChecker::visitAssign(AssignExpr& node) {
    TypeRef target = typeOf(node.target.get());
    TypeRef value = typeOf(node.value.get());
    node.type = errorType();
    if (target->isError() || !node.target || !isVariable(*node.target)) {
        return;
    }
    if (target->isArray()) {
        report(*node.target, "array-assignment", "a whole array cannot be assigned");
        return;
    }
    if (!compatible(*target, *value)) {
        report(*node.value, "assignment-type-mismatch",
               "cannot assign a value of type " + typeName(*value) + " to " + describeTarget(*node.target) +
                   " of type " + typeName(*target));
        return;
    }
    node.type = target;
}

void TypeChecker::visitCall(CallExpr& node) {
    for (auto& argument : node.arguments) {
        typeOf(argument.get());
    }
    node.type = errorType();
    if (!node.callee) {
        return;
    }
    node.callee->type = errorType();
    const Symbol* symbol = table_.symbolFor(*node.callee);
    if (symbol == nullptr) {
        return;
    }
    if (symbol->kind != SymbolKind::Function) {
        report(*node.callee, "not-a-function",
               "'" + node.callee->name + "' is a " + std::string(symbolKindName(symbol->kind)) + " of type " +
                   typeName(*symbol->type) + " and cannot be called");
        return;
    }
    node.callee->type = symbol->type;
    node.type = symbol->type->returnType->isArray() ? errorType() : symbol->type->returnType;
    const auto* declaration = dynamic_cast<const FuncDecl*>(symbol->declaration);
    if (declaration == nullptr || !declaration->hasBrokenHeader) {
        checkArguments(node, *symbol->type);
    }
}

void TypeChecker::checkArguments(const CallExpr& call, const Type& function) {
    std::size_t expected = function.paramTypes.size();
    std::size_t given = call.arguments.size();
    if (given != expected) {
        report(*call.callee, "wrong-argument-count",
               "function '" + call.callee->name + "' takes " + std::to_string(expected) +
                   (expected == 1 ? " argument but " : " arguments but ") + std::to_string(given) +
                   (given == 1 ? " was given" : " were given"));
        return;
    }
    for (std::size_t i = 0; i < given; ++i) {
        const Expr& argument = *call.arguments[i];
        if (!compatible(*function.paramTypes[i], *argument.type)) {
            report(argument, "argument-type-mismatch",
                   "argument " + std::to_string(i + 1) + " of '" + call.callee->name + "' must be " +
                       typeName(*function.paramTypes[i]) + " but is " + typeName(*argument.type));
        }
    }
}

void TypeChecker::visitIndex(IndexExpr& node) {
    TypeRef array = typeOf(node.array.get());
    TypeRef index = typeOf(node.index.get());
    node.type = errorType();
    if (!array->isError() && !array->isArray()) {
        report(*node.array, "not-an-array",
               "only an array can be indexed but this value has type " + typeName(*array));
        return;
    }
    if (!index->isError() && !isInteger(*index)) {
        report(*node.index, "invalid-index-type", "an array index must be integer but is " + typeName(*index));
        return;
    }
    if (array->isArray() && !index->isError()) {
        node.type = array->elementType;
    }
}

void TypeChecker::visitInitializerList(InitializerList& node) {
    for (auto& element : node.elements) {
        typeOf(element.get());
    }
    node.type = errorType();
}

}
