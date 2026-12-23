#include "ast/AstPrinter.hpp"

#include "ast/AstVisitor.hpp"
#include "semantic/Type.hpp"

#include <cstdio>
#include <ostream>
#include <sstream>

namespace bminor {

namespace {

std::string quoted(std::string_view text, char quote) {
    return quote + escapeLiteralText(text, quote) + quote;
}

class AstPrinter final : public AstVisitor {
public:
    AstPrinter(std::ostream& out, bool showTypes) : out_(out), showTypes_(showTypes) {}

    void print(Node& root) { root.accept(*this); }

    void visitProgram(Program& node) override {
        header(node, "");
        for (std::size_t i = 0; i < node.declarations.size(); ++i) {
            child(indexed("declarations", i), node.declarations[i].get());
        }
    }

    void visitVarDecl(VarDecl& node) override {
        header(node, "name='" + node.name + "'");
        child("declaredType", node.declaredType.get());
        child("initializer", node.initializer.get());
    }

    void visitFuncDecl(FuncDecl& node) override {
        header(node, "name='" + node.name + "'" + (node.isPrototype() ? ", prototype" : ""));
        child("returnType", node.returnType.get());
        for (std::size_t i = 0; i < node.params.size(); ++i) {
            child(indexed("params", i), node.params[i].get());
        }
        child("body", node.body.get());
    }

    void visitParam(Param& node) override {
        header(node, "name='" + node.name + "'");
        child("declaredType", node.declaredType.get());
    }

    void visitPrimitiveType(PrimitiveType& node) override {
        header(node, "name='" + std::string(primitiveName(node.kind)) + "'");
    }

    void visitArrayType(ArrayType& node) override {
        header(node, "");
        child("size", node.size.get());
        child("elementType", node.elementType.get());
    }

    void visitBlock(BlockStmt& node) override {
        header(node, "");
        for (std::size_t i = 0; i < node.statements.size(); ++i) {
            child(indexed("statements", i), node.statements[i].get());
        }
    }

    void visitDeclStmt(DeclStmt& node) override {
        header(node, "");
        child("declaration", node.declaration.get());
    }

    void visitExprStmt(ExprStmt& node) override {
        header(node, "");
        child("expression", node.expression.get());
    }

    void visitIf(IfStmt& node) override {
        header(node, "");
        child("condition", node.condition.get());
        child("then", node.thenBranch.get());
        child("else", node.elseBranch.get());
    }

    void visitFor(ForStmt& node) override {
        header(node, "");
        child("init", node.init.get());
        child("condition", node.condition.get());
        child("step", node.step.get());
        child("body", node.body.get());
    }

    void visitPrint(PrintStmt& node) override {
        header(node, "");
        for (std::size_t i = 0; i < node.values.size(); ++i) {
            child(indexed("values", i), node.values[i].get());
        }
    }

    void visitReturn(ReturnStmt& node) override {
        header(node, "");
        child("value", node.value.get());
    }

    void visitIdentifier(Identifier& node) override {
        header(node, "name='" + node.name + "'");
    }

    void visitIntegerLiteral(IntegerLiteral& node) override {
        header(node, "value=" + std::to_string(node.value));
    }

    void visitCharLiteral(CharLiteral& node) override {
        header(node, "value=" + quoted(std::string_view(&node.value, 1), '\''));
    }

    void visitStringLiteral(StringLiteral& node) override {
        header(node, "value=" + quoted(node.value, '"'));
    }

    void visitBooleanLiteral(BooleanLiteral& node) override {
        header(node, node.value ? "value=true" : "value=false");
    }

    void visitBinary(BinaryExpr& node) override {
        header(node, "op='" + std::string(operatorSpelling(node.op)) + "'");
        child("left", node.left.get());
        child("right", node.right.get());
    }

    void visitUnary(UnaryExpr& node) override {
        header(node, "op='" + std::string(operatorSpelling(node.op)) + "'");
        child("operand", node.operand.get());
    }

    void visitPostfix(PostfixExpr& node) override {
        header(node, "op='" + std::string(operatorSpelling(node.op)) + "'");
        child("operand", node.operand.get());
    }

    void visitAssign(AssignExpr& node) override {
        header(node, "");
        child("target", node.target.get());
        child("value", node.value.get());
    }

    void visitCall(CallExpr& node) override {
        header(node, "callee='" + (node.callee ? node.callee->name : std::string()) + "'");
        if (showTypes_) {
            child("callee", node.callee.get());
        }
        for (std::size_t i = 0; i < node.arguments.size(); ++i) {
            child(indexed("args", i), node.arguments[i].get());
        }
    }

    void visitIndex(IndexExpr& node) override {
        header(node, "");
        child("array", node.array.get());
        child("index", node.index.get());
    }

    void visitInitializerList(InitializerList& node) override {
        header(node, "");
        for (std::size_t i = 0; i < node.elements.size(); ++i) {
            child(indexed("elements", i), node.elements[i].get());
        }
    }

private:
    static std::string indexed(const char* field, std::size_t index) {
        return std::string(field) + "[" + std::to_string(index) + "]";
    }

    void header(const Node& node, const std::string& attributes) {
        out_ << std::string(depth_ * 2, ' ');
        if (!label_.empty()) {
            out_ << label_ << ": ";
        }
        out_ << node.nodeName() << '(';
        if (!attributes.empty()) {
            out_ << attributes << ", ";
        }
        out_ << "loc=" << node.location.lineColumn();
        if (!showTypes_) {
            out_ << ", type=null";
        } else if (node.type) {
            out_ << ", type=" << typeName(*node.type);
        }
        out_ << ")\n";
    }

    void child(std::string label, Node* node) {
        if (node == nullptr) {
            return;
        }
        std::string savedLabel = std::move(label_);
        label_ = std::move(label);
        ++depth_;
        node->accept(*this);
        --depth_;
        label_ = std::move(savedLabel);
    }

    std::ostream& out_;
    bool showTypes_;
    std::size_t depth_ = 0;
    std::string label_;
};

}

std::string escapeLiteralText(std::string_view text, char quote) {
    std::string result;
    for (char c : text) {
        unsigned char byte = static_cast<unsigned char>(c);
        if (c == '\n') {
            result += "\\n";
        } else if (c == '\0') {
            result += "\\0";
        } else if (c == '\\') {
            result += "\\\\";
        } else if (c == quote) {
            result += '\\';
            result += c;
        } else if (byte < 0x20 || byte == 0x7F) {
            char buffer[8];
            std::snprintf(buffer, sizeof(buffer), "\\x%02X", static_cast<unsigned>(byte));
            result += buffer;
        } else {
            result += c;
        }
    }
    return result;
}

void printAst(std::ostream& out, Node& root, bool showTypes) {
    AstPrinter(out, showTypes).print(root);
}

std::string astToString(Node& root, bool showTypes) {
    std::ostringstream out;
    printAst(out, root, showTypes);
    return out.str();
}

}
