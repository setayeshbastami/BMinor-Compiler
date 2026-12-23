#include "ast/AstPrinter.hpp"
#include "ast/AstVisitor.hpp"
#include "framework/TestFramework.hpp"
#include "semantic/Type.hpp"

using namespace bminor;

namespace {

SourceLocation at(int line, int column) {
    SourceLocation location;
    location.line = line;
    location.column = column;
    return location;
}

std::unique_ptr<Identifier> name(const char* text, int line, int column) {
    return std::make_unique<Identifier>(at(line, column), text);
}

std::unique_ptr<IntegerLiteral> number(std::int64_t value, int line, int column) {
    return std::make_unique<IntegerLiteral>(at(line, column), value);
}

std::unique_ptr<PrimitiveType> primitive(PrimitiveKind kind, int line, int column) {
    return std::make_unique<PrimitiveType>(at(line, column), kind);
}

std::unique_ptr<ReturnStmt> specReturn() {
    auto call = std::make_unique<CallExpr>(at(3, 16), name("factorial", 3, 16));
    call->arguments.push_back(std::make_unique<BinaryExpr>(at(3, 26), at(3, 28), BinaryOp::Subtract,
                                                           name("n", 3, 26), number(1, 3, 30)));
    auto product = std::make_unique<BinaryExpr>(at(3, 12), at(3, 14), BinaryOp::Multiply, name("n", 3, 12),
                                                std::move(call));
    auto statement = std::make_unique<ReturnStmt>(at(3, 5));
    statement->value = std::move(product);
    return statement;
}

class NameCollector final : public RecursiveAstVisitor {
public:
    void visitIdentifier(Identifier& node) override { names.push_back(node.name); }
    void visitVarDecl(VarDecl& node) override {
        names.push_back("decl " + node.name);
        RecursiveAstVisitor::visitVarDecl(node);
    }
    void visitParam(Param& node) override {
        names.push_back("param " + node.name);
        RecursiveAstVisitor::visitParam(node);
    }

    std::vector<std::string> names;
};

}

TEST_CASE("ast", "spec example for a return statement") {
    auto statement = specReturn();
    CHECK_EQ(astToString(*statement), "ReturnStmt(loc=3:5, type=null)\n"
                                      "  value: BinaryExpr(op='*', loc=3:12, type=null)\n"
                                      "    left: Identifier(name='n', loc=3:12, type=null)\n"
                                      "    right: CallExpr(callee='factorial', loc=3:16, type=null)\n"
                                      "      args[0]: BinaryExpr(op='-', loc=3:26, type=null)\n"
                                      "        left: Identifier(name='n', loc=3:26, type=null)\n"
                                      "        right: IntLiteral(value=1, loc=3:30, type=null)\n");
}

TEST_CASE("ast", "declarations and types") {
    Program program(at(1, 1));
    auto function = std::make_unique<FuncDecl>(at(1, 1), "sum");
    function->returnType = primitive(PrimitiveKind::Integer, 1, 16);
    auto param = std::make_unique<Param>(at(1, 25), "a");
    auto arrayType = std::make_unique<ArrayType>(at(1, 28));
    arrayType->elementType = primitive(PrimitiveKind::Integer, 1, 37);
    param->declaredType = std::move(arrayType);
    function->params.push_back(std::move(param));
    function->body = std::make_unique<BlockStmt>(at(1, 48));
    program.declarations.push_back(std::move(function));

    auto global = std::make_unique<VarDecl>(at(2, 1), "grid");
    auto outer = std::make_unique<ArrayType>(at(2, 7));
    outer->size = number(2, 2, 14);
    outer->elementType = primitive(PrimitiveKind::Boolean, 2, 17);
    global->declaredType = std::move(outer);
    auto values = std::make_unique<InitializerList>(at(2, 27));
    values->elements.push_back(std::make_unique<BooleanLiteral>(at(2, 28), true));
    values->elements.push_back(std::make_unique<BooleanLiteral>(at(2, 34), false));
    global->initializer = std::move(values);
    program.declarations.push_back(std::move(global));

    auto prototype = std::make_unique<FuncDecl>(at(3, 1), "show");
    prototype->returnType = primitive(PrimitiveKind::Void, 3, 16);
    program.declarations.push_back(std::move(prototype));

    CHECK_EQ(astToString(program), "Program(loc=1:1, type=null)\n"
                                   "  declarations[0]: FuncDecl(name='sum', loc=1:1, type=null)\n"
                                   "    returnType: PrimitiveType(name='integer', loc=1:16, type=null)\n"
                                   "    params[0]: Param(name='a', loc=1:25, type=null)\n"
                                   "      declaredType: ArrayType(loc=1:28, type=null)\n"
                                   "        elementType: PrimitiveType(name='integer', loc=1:37, type=null)\n"
                                   "    body: Block(loc=1:48, type=null)\n"
                                   "  declarations[1]: VarDecl(name='grid', loc=2:1, type=null)\n"
                                   "    declaredType: ArrayType(loc=2:7, type=null)\n"
                                   "      size: IntLiteral(value=2, loc=2:14, type=null)\n"
                                   "      elementType: PrimitiveType(name='boolean', loc=2:17, type=null)\n"
                                   "    initializer: InitializerList(loc=2:27, type=null)\n"
                                   "      elements[0]: BooleanLiteral(value=true, loc=2:28, type=null)\n"
                                   "      elements[1]: BooleanLiteral(value=false, loc=2:34, type=null)\n"
                                   "  declarations[2]: FuncDecl(name='show', prototype, loc=3:1, type=null)\n"
                                   "    returnType: PrimitiveType(name='void', loc=3:16, type=null)\n");
}

TEST_CASE("ast", "statements with optional parts") {
    auto block = std::make_unique<BlockStmt>(at(1, 1));
    auto loop = std::make_unique<ForStmt>(at(2, 3));
    loop->condition =
        std::make_unique<BinaryExpr>(at(2, 10), at(2, 12), BinaryOp::Less, name("i", 2, 10), number(3, 2, 14));
    loop->body = std::make_unique<ExprStmt>(
        at(2, 18), std::make_unique<PostfixExpr>(at(2, 18), at(2, 19), PostfixOp::Increment, name("i", 2, 18)));
    block->statements.push_back(std::move(loop));

    auto branch = std::make_unique<IfStmt>(at(3, 3));
    branch->condition = std::make_unique<UnaryExpr>(at(3, 7), UnaryOp::Not, name("done", 3, 8));
    auto print = std::make_unique<PrintStmt>(at(3, 14));
    print->values.push_back(std::make_unique<StringLiteral>(at(3, 20), "say \"hi\"\n"));
    print->values.push_back(std::make_unique<CharLiteral>(at(3, 34), '\''));
    branch->thenBranch = std::move(print);
    branch->elseBranch = std::make_unique<ReturnStmt>(at(3, 44));
    block->statements.push_back(std::move(branch));

    auto local = std::make_unique<VarDecl>(at(4, 3), "x");
    local->declaredType = primitive(PrimitiveKind::Char, 4, 6);
    block->statements.push_back(std::make_unique<DeclStmt>(at(4, 3), std::move(local)));

    auto store = std::make_unique<AssignExpr>(
        at(5, 3), at(5, 8), std::make_unique<IndexExpr>(at(5, 3), at(5, 4), name("a", 5, 3), number(0, 5, 5)),
        std::make_unique<CharLiteral>(at(5, 10), '\0'));
    block->statements.push_back(std::make_unique<ExprStmt>(at(5, 3), std::move(store)));

    CHECK_EQ(astToString(*block), "Block(loc=1:1, type=null)\n"
                                  "  statements[0]: ForStmt(loc=2:3, type=null)\n"
                                  "    condition: BinaryExpr(op='<', loc=2:10, type=null)\n"
                                  "      left: Identifier(name='i', loc=2:10, type=null)\n"
                                  "      right: IntLiteral(value=3, loc=2:14, type=null)\n"
                                  "    body: ExprStmt(loc=2:18, type=null)\n"
                                  "      expression: PostfixExpr(op='++', loc=2:18, type=null)\n"
                                  "        operand: Identifier(name='i', loc=2:18, type=null)\n"
                                  "  statements[1]: IfStmt(loc=3:3, type=null)\n"
                                  "    condition: UnaryExpr(op='!', loc=3:7, type=null)\n"
                                  "      operand: Identifier(name='done', loc=3:8, type=null)\n"
                                  "    then: PrintStmt(loc=3:14, type=null)\n"
                                  "      values[0]: StringLiteral(value=\"say \\\"hi\\\"\\n\", loc=3:20, type=null)\n"
                                  "      values[1]: CharLiteral(value='\\'', loc=3:34, type=null)\n"
                                  "    else: ReturnStmt(loc=3:44, type=null)\n"
                                  "  statements[2]: DeclStmt(loc=4:3, type=null)\n"
                                  "    declaration: VarDecl(name='x', loc=4:3, type=null)\n"
                                  "      declaredType: PrimitiveType(name='char', loc=4:6, type=null)\n"
                                  "  statements[3]: ExprStmt(loc=5:3, type=null)\n"
                                  "    expression: AssignExpr(loc=5:3, type=null)\n"
                                  "      target: IndexExpr(loc=5:3, type=null)\n"
                                  "        array: Identifier(name='a', loc=5:3, type=null)\n"
                                  "        index: IntLiteral(value=0, loc=5:5, type=null)\n"
                                  "      value: CharLiteral(value='\\0', loc=5:10, type=null)\n");
}

TEST_CASE("ast", "type field starts empty and is printed only when asked") {
    auto identifier = name("count", 1, 1);
    CHECK(identifier->type == nullptr);
    CHECK_EQ(astToString(*identifier, true), "Identifier(name='count', loc=1:1, type=null)\n");
    identifier->type = arrayType(integerType(), 3);
    CHECK_EQ(astToString(*identifier), "Identifier(name='count', loc=1:1, type=null)\n");
    CHECK_EQ(astToString(*identifier, true), "Identifier(name='count', loc=1:1, type=array [3] integer)\n");

    auto array = std::make_shared<ArrayType>(at(1, 1));
    array->size = number(5, 1, 1);
    array->elementType = primitive(PrimitiveKind::String, 1, 1);
    CHECK_EQ(typeToString(*array), "array [5] string");
    auto open = std::make_shared<ArrayType>(at(1, 1));
    open->elementType = std::move(array->elementType);
    CHECK_EQ(typeToString(*open), "array [] string");
}

TEST_CASE("ast", "every node keeps a location") {
    auto statement = specReturn();
    auto* product = dynamic_cast<BinaryExpr*>(statement->value.get());
    REQUIRE(product != nullptr);
    CHECK_EQ(product->location.lineColumn(), "3:12");
    CHECK_EQ(product->operatorLocation.lineColumn(), "3:14");
    CHECK_EQ(product->left->location.lineColumn(), "3:12");
    auto* call = dynamic_cast<CallExpr*>(product->right.get());
    REQUIRE(call != nullptr);
    CHECK_EQ(call->callee->location.lineColumn(), "3:16");
}

TEST_CASE("ast", "recursive visitor reaches every node in source order") {
    Program program(at(1, 1));
    auto function = std::make_unique<FuncDecl>(at(1, 1), "f");
    function->returnType = primitive(PrimitiveKind::Integer, 1, 1);
    auto param = std::make_unique<Param>(at(1, 1), "n");
    param->declaredType = primitive(PrimitiveKind::Integer, 1, 1);
    function->params.push_back(std::move(param));
    function->body = std::make_unique<BlockStmt>(at(1, 1));
    auto local = std::make_unique<VarDecl>(at(1, 1), "x");
    local->declaredType = primitive(PrimitiveKind::Integer, 1, 1);
    local->initializer = name("n", 1, 1);
    function->body->statements.push_back(std::make_unique<DeclStmt>(at(1, 1), std::move(local)));
    function->body->statements.push_back(specReturn());
    program.declarations.push_back(std::move(function));

    NameCollector collector;
    program.accept(collector);
    CHECK_EQ(collector.names, (std::vector<std::string>{"param n", "decl x", "n", "n", "factorial", "n"}));
}

TEST_CASE("ast", "operator spellings") {
    const BinaryOp binary[] = {BinaryOp::Add,  BinaryOp::Subtract,  BinaryOp::Multiply, BinaryOp::Divide,
                               BinaryOp::Modulo, BinaryOp::Power,   BinaryOp::Less,     BinaryOp::LessEqual,
                               BinaryOp::Greater, BinaryOp::GreaterEqual, BinaryOp::Equal, BinaryOp::NotEqual,
                               BinaryOp::And,  BinaryOp::Or};
    std::string spelled;
    for (BinaryOp op : binary) {
        spelled += std::string(operatorSpelling(op)) + " ";
    }
    CHECK_EQ(spelled, "+ - * / % ^ < <= > >= == != && || ");
    CHECK_EQ(operatorSpelling(UnaryOp::Negate), "-");
    CHECK_EQ(operatorSpelling(UnaryOp::Not), "!");
    CHECK_EQ(operatorSpelling(PostfixOp::Increment), "++");
    CHECK_EQ(operatorSpelling(PostfixOp::Decrement), "--");
    CHECK_EQ(primitiveName(PrimitiveKind::String), "string");
}

TEST_CASE("ast", "literal escaping") {
    CHECK_EQ(escapeLiteralText("a\nb\\c", '"'), "a\\nb\\\\c");
    CHECK_EQ(escapeLiteralText("it's", '\''), "it\\'s");
    CHECK_EQ(escapeLiteralText("it's", '"'), "it's");
    CHECK_EQ(escapeLiteralText(std::string("\x01", 1), '"'), "\\x01");
}
