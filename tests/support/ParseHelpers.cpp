#include "support/ParseHelpers.hpp"

#include "ast/AstPrinter.hpp"
#include "lexer/Lexer.hpp"
#include "parser/Parser.hpp"

namespace bmtest {

using namespace bminor;

std::string ParseResult::ast() const {
    return astToString(*program);
}

std::vector<std::string> ParseResult::errors() const {
    std::vector<std::string> result;
    for (const Diagnostic& diagnostic : diagnostics.sortedByPosition()) {
        result.push_back(diagnostic.location.lineColumn() + " " + diagnostic.message);
    }
    return result;
}

ParseResult parseText(std::string text) {
    ParseResult result;
    result.source = SourceFile::fromString("test.bminor", std::move(text));
    Lexer lexer(result.source, result.diagnostics);
    result.tokens = lexer.tokenize();
    Parser parser(result.tokens, result.diagnostics);
    result.program = parser.parseProgram();
    result.errorOffsets = parser.errorTokenOffsets();
    return result;
}

std::vector<std::string> errorsOf(std::string text) {
    return parseText(std::move(text)).errors();
}

std::string bracketed(const Expr& expression) {
    if (auto* identifier = dynamic_cast<const Identifier*>(&expression)) {
        return identifier->name;
    }
    if (auto* integer = dynamic_cast<const IntegerLiteral*>(&expression)) {
        return std::to_string(integer->value);
    }
    if (auto* character = dynamic_cast<const CharLiteral*>(&expression)) {
        return "'" + escapeLiteralText(std::string(1, character->value), '\'') + "'";
    }
    if (auto* text = dynamic_cast<const StringLiteral*>(&expression)) {
        return "\"" + escapeLiteralText(text->value, '"') + "\"";
    }
    if (auto* boolean = dynamic_cast<const BooleanLiteral*>(&expression)) {
        return boolean->value ? "true" : "false";
    }
    if (auto* binary = dynamic_cast<const BinaryExpr*>(&expression)) {
        return "(" + bracketed(*binary->left) + " " + std::string(operatorSpelling(binary->op)) + " " +
               bracketed(*binary->right) + ")";
    }
    if (auto* unary = dynamic_cast<const UnaryExpr*>(&expression)) {
        return "(" + std::string(operatorSpelling(unary->op)) + bracketed(*unary->operand) + ")";
    }
    if (auto* postfix = dynamic_cast<const PostfixExpr*>(&expression)) {
        return "(" + bracketed(*postfix->operand) + std::string(operatorSpelling(postfix->op)) + ")";
    }
    if (auto* assign = dynamic_cast<const AssignExpr*>(&expression)) {
        return "(" + bracketed(*assign->target) + " = " + bracketed(*assign->value) + ")";
    }
    if (auto* call = dynamic_cast<const CallExpr*>(&expression)) {
        std::string text = call->callee->name + "(";
        for (std::size_t i = 0; i < call->arguments.size(); ++i) {
            text += (i == 0 ? "" : ", ") + bracketed(*call->arguments[i]);
        }
        return text + ")";
    }
    if (auto* index = dynamic_cast<const IndexExpr*>(&expression)) {
        return bracketed(*index->array) + "[" + bracketed(*index->index) + "]";
    }
    if (auto* list = dynamic_cast<const InitializerList*>(&expression)) {
        std::string text = "{";
        for (std::size_t i = 0; i < list->elements.size(); ++i) {
            text += (i == 0 ? "" : ", ") + bracketed(*list->elements[i]);
        }
        return text + "}";
    }
    return "?";
}

std::string expressionShape(const std::string& expression) {
    ParseResult result = parseText("f: function void () = {\n" + expression + ";\n}");
    if (result.diagnostics.hasErrors()) {
        return "error " + result.errors().front();
    }
    auto* function = dynamic_cast<FuncDecl*>(result.program->declarations.at(0).get());
    if (function == nullptr || function->body == nullptr || function->body->statements.size() != 1) {
        return "unexpected tree";
    }
    auto* statement = dynamic_cast<ExprStmt*>(function->body->statements[0].get());
    if (statement == nullptr) {
        return "not an expression statement";
    }
    return bracketed(*statement->expression);
}

}
