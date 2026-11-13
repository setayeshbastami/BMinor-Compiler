#include "parser/Parser.hpp"

namespace bminor {

namespace {

std::string expectedText(TokenKind kind) {
    if (kind == TokenKind::Identifier) {
        return "a name";
    }
    return "'" + std::string(tokenSpelling(kind)) + "'";
}

std::optional<PrimitiveKind> primitiveFor(TokenKind kind) {
    switch (kind) {
    case TokenKind::KwInteger: return PrimitiveKind::Integer;
    case TokenKind::KwBoolean: return PrimitiveKind::Boolean;
    case TokenKind::KwChar: return PrimitiveKind::Char;
    case TokenKind::KwString: return PrimitiveKind::String;
    case TokenKind::KwVoid: return PrimitiveKind::Void;
    default: return std::nullopt;
    }
}

}

bool isAssignable(const Expr& expression) {
    return dynamic_cast<const Identifier*>(&expression) != nullptr ||
           dynamic_cast<const IndexExpr*>(&expression) != nullptr;
}

Parser::Parser(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics) : diagnostics_(diagnostics) {
    for (const Token& token : tokens) {
        if (!token.isTrivia() && !token.is(TokenKind::Invalid)) {
            tokens_.push_back(token);
        }
    }
    if (tokens_.empty() || !tokens_.back().is(TokenKind::EndOfFile)) {
        Token end;
        end.kind = TokenKind::EndOfFile;
        if (!tokens.empty()) {
            end.location = tokens.back().location;
        }
        tokens_.push_back(end);
    }
}

const Token& Parser::peekToken(std::size_t ahead) const {
    std::size_t index = position_ + ahead;
    return index < tokens_.size() ? tokens_[index] : tokens_.back();
}

const Token& Parser::advance() {
    const Token& token = tokens_[position_];
    if (!token.is(TokenKind::EndOfFile)) {
        ++position_;
    }
    return token;
}

bool Parser::accept(TokenKind kind) {
    if (!check(kind)) {
        return false;
    }
    advance();
    return true;
}

const Token& Parser::expect(TokenKind kind, std::string_view context) {
    if (check(kind)) {
        return advance();
    }
    std::string message = "expected " + expectedText(kind);
    if (!context.empty()) {
        message += " ";
        message += context;
    }
    message += " but found " + describeToken(current());
    fail(current(), message);
}

void Parser::reportError(const Token& at, const std::string& message) {
    if (panicking_) {
        return;
    }
    diagnostics_.report(DiagnosticKind::SyntaxError, at.location, at.length(), message);
    if (!at.is(TokenKind::EndOfFile)) {
        errorTokenOffsets_.push_back(at.location.offset);
    }
}

void Parser::fail(const Token& at, const std::string& message) {
    reportError(at, message);
    panicking_ = true;
    throw ParseFailure{};
}

std::unique_ptr<Program> Parser::parseProgram() {
    SourceLocation start;
    start.file = tokens_.back().location.file;
    auto program = std::make_unique<Program>(start);
    try {
        while (!check(TokenKind::EndOfFile)) {
            program->declarations.push_back(parseDeclaration(true));
        }
    } catch (const ParseFailure&) {
    }
    return program;
}

DeclPtr Parser::parseDeclaration(bool topLevel) {
    if (!check(TokenKind::Identifier)) {
        fail(current(), "expected a declaration but found " + describeToken(current()));
    }
    const Token& nameToken = advance();
    expect(TokenKind::Colon, "after the name in a declaration");
    if (check(TokenKind::KwFunction)) {
        return parseFunctionRest(nameToken, topLevel);
    }
    return parseVariableRest(nameToken);
}

std::unique_ptr<FuncDecl> Parser::parseFunctionRest(const Token& nameToken, bool topLevel) {
    advance();
    auto function = std::make_unique<FuncDecl>(nameToken.location, nameToken.lexeme);
    function->returnType = parseType();
    expect(TokenKind::LeftParen, "after the return type");
    if (!check(TokenKind::RightParen)) {
        function->params.push_back(parseParam());
        while (accept(TokenKind::Comma)) {
            function->params.push_back(parseParam());
        }
    }
    expect(TokenKind::RightParen, "to close the parameter list");

    if (check(TokenKind::Assign)) {
        const Token& equals = advance();
        if (!topLevel) {
            reportError(equals, "function definitions cannot be nested inside a block");
        }
        function->body = parseBlock();
    } else if (check(TokenKind::LeftBrace)) {
        reportError(current(), "expected '=' before the body of function '" + function->name + "'");
        function->body = parseBlock();
    } else if (!accept(TokenKind::Semicolon)) {
        fail(current(), "expected '=' or ';' after the function header but found " + describeToken(current()));
    }
    return function;
}

std::unique_ptr<VarDecl> Parser::parseVariableRest(const Token& nameToken) {
    auto variable = std::make_unique<VarDecl>(nameToken.location, nameToken.lexeme);
    variable->declaredType = parseType();
    if (accept(TokenKind::Assign)) {
        variable->initializer = parseInitializer();
    }
    expect(TokenKind::Semicolon, "after the variable declaration");
    return variable;
}

std::unique_ptr<Param> Parser::parseParam() {
    const Token& nameToken = expect(TokenKind::Identifier, "for the parameter");
    auto param = std::make_unique<Param>(nameToken.location, nameToken.lexeme);
    expect(TokenKind::Colon, "after the parameter name");
    param->declaredType = parseType();
    return param;
}

TypePtr Parser::parseType() {
    if (std::optional<PrimitiveKind> primitive = primitiveFor(current().kind)) {
        const Token& keyword = advance();
        return std::make_unique<PrimitiveType>(keyword.location, *primitive);
    }
    if (check(TokenKind::KwArray)) {
        const Token& keyword = advance();
        auto array = std::make_unique<ArrayType>(keyword.location);
        expect(TokenKind::LeftBracket, "after 'array'");
        if (!check(TokenKind::RightBracket)) {
            array->size = parseExpression();
        }
        expect(TokenKind::RightBracket, "to close the array size");
        array->elementType = parseType();
        return array;
    }
    fail(current(), "expected a type but found " + describeToken(current()));
}

ExprPtr Parser::parseInitializer() {
    if (!check(TokenKind::LeftBrace)) {
        return parseExpression();
    }
    const Token& brace = advance();
    auto list = std::make_unique<InitializerList>(brace.location);
    list->elements.push_back(parseInitializer());
    while (accept(TokenKind::Comma)) {
        list->elements.push_back(parseInitializer());
    }
    expect(TokenKind::RightBrace, "to close the initializer list");
    return list;
}

StmtPtr Parser::parseStatement() {
    switch (current().kind) {
    case TokenKind::LeftBrace:
        return parseBlock();
    case TokenKind::KwIf:
        return parseIf();
    case TokenKind::KwFor:
        return parseFor();
    case TokenKind::KwPrint:
        return parsePrint();
    case TokenKind::KwReturn:
        return parseReturn();
    default:
        break;
    }
    if (check(TokenKind::Identifier) && peekToken(1).is(TokenKind::Colon)) {
        SourceLocation location = current().location;
        return std::make_unique<DeclStmt>(location, parseDeclaration(false));
    }
    return parseExpressionStatement();
}

StmtPtr Parser::parseIf() {
    const Token& keyword = advance();
    auto statement = std::make_unique<IfStmt>(keyword.location);
    expect(TokenKind::LeftParen, "after 'if'");
    statement->condition = parseExpression();
    expect(TokenKind::RightParen, "after the if condition");
    statement->thenBranch = parseStatement();
    if (accept(TokenKind::KwElse)) {
        statement->elseBranch = parseStatement();
    }
    return statement;
}

StmtPtr Parser::parseFor() {
    const Token& keyword = advance();
    auto statement = std::make_unique<ForStmt>(keyword.location);
    expect(TokenKind::LeftParen, "after 'for'");
    if (!check(TokenKind::Semicolon)) {
        statement->init = parseExpression();
    }
    expect(TokenKind::Semicolon, "after the loop initializer");
    if (!check(TokenKind::Semicolon)) {
        statement->condition = parseExpression();
    }
    expect(TokenKind::Semicolon, "after the loop condition");
    if (!check(TokenKind::RightParen)) {
        statement->step = parseExpression();
    }
    expect(TokenKind::RightParen, "to close the for header");
    statement->body = parseStatement();
    return statement;
}

StmtPtr Parser::parsePrint() {
    const Token& keyword = advance();
    auto statement = std::make_unique<PrintStmt>(keyword.location);
    if (!check(TokenKind::Semicolon)) {
        statement->values = parseExpressionList();
    }
    expect(TokenKind::Semicolon, "after the print statement");
    return statement;
}

StmtPtr Parser::parseReturn() {
    const Token& keyword = advance();
    auto statement = std::make_unique<ReturnStmt>(keyword.location);
    if (!check(TokenKind::Semicolon)) {
        statement->value = parseExpression();
    }
    expect(TokenKind::Semicolon, "after the return statement");
    return statement;
}

std::unique_ptr<BlockStmt> Parser::parseBlock() {
    const Token& brace = expect(TokenKind::LeftBrace, "to start a block");
    auto block = std::make_unique<BlockStmt>(brace.location);
    while (!check(TokenKind::RightBrace) && !check(TokenKind::EndOfFile)) {
        block->statements.push_back(parseStatement());
    }
    expect(TokenKind::RightBrace, "to close the block");
    return block;
}

StmtPtr Parser::parseExpressionStatement() {
    SourceLocation location = current().location;
    ExprPtr expression = parseExpression();
    expect(TokenKind::Semicolon, "after the expression");
    return std::make_unique<ExprStmt>(location, std::move(expression));
}

ExprPtr Parser::parseExpression() {
    return parseAssignment();
}

ExprPtr Parser::parseAssignment() {
    ExprPtr target = parseLogical();
    if (!check(TokenKind::Assign)) {
        return target;
    }
    const Token& equals = advance();
    if (!isAssignable(*target)) {
        reportError(equals, "the left side of '=' must be a variable or an array element");
    }
    ExprPtr value = parseAssignment();
    return std::make_unique<AssignExpr>(equals.location, std::move(target), std::move(value));
}

std::optional<BinaryOp> Parser::currentBinaryOp(
    std::initializer_list<std::pair<TokenKind, BinaryOp>> operators) const {
    for (const auto& [kind, op] : operators) {
        if (check(kind)) {
            return op;
        }
    }
    return std::nullopt;
}

ExprPtr Parser::parseLogical() {
    ExprPtr left = parseComparison();
    while (auto op = currentBinaryOp({{TokenKind::AndAnd, BinaryOp::And}, {TokenKind::OrOr, BinaryOp::Or}})) {
        const Token& opToken = advance();
        ExprPtr right = parseComparison();
        left = std::make_unique<BinaryExpr>(opToken.location, *op, std::move(left), std::move(right));
    }
    return left;
}

ExprPtr Parser::parseComparison() {
    ExprPtr left = parseAdditive();
    while (auto op = currentBinaryOp({{TokenKind::Less, BinaryOp::Less},
                                      {TokenKind::LessEqual, BinaryOp::LessEqual},
                                      {TokenKind::Greater, BinaryOp::Greater},
                                      {TokenKind::GreaterEqual, BinaryOp::GreaterEqual},
                                      {TokenKind::EqualEqual, BinaryOp::Equal},
                                      {TokenKind::NotEqual, BinaryOp::NotEqual}})) {
        const Token& opToken = advance();
        ExprPtr right = parseAdditive();
        left = std::make_unique<BinaryExpr>(opToken.location, *op, std::move(left), std::move(right));
    }
    return left;
}

ExprPtr Parser::parseAdditive() {
    ExprPtr left = parseTerm();
    while (auto op = currentBinaryOp({{TokenKind::Plus, BinaryOp::Add}, {TokenKind::Minus, BinaryOp::Subtract}})) {
        const Token& opToken = advance();
        ExprPtr right = parseTerm();
        left = std::make_unique<BinaryExpr>(opToken.location, *op, std::move(left), std::move(right));
    }
    return left;
}

ExprPtr Parser::parseTerm() {
    ExprPtr left = parsePower();
    while (auto op = currentBinaryOp({{TokenKind::Star, BinaryOp::Multiply},
                                      {TokenKind::Slash, BinaryOp::Divide},
                                      {TokenKind::Percent, BinaryOp::Modulo}})) {
        const Token& opToken = advance();
        ExprPtr right = parsePower();
        left = std::make_unique<BinaryExpr>(opToken.location, *op, std::move(left), std::move(right));
    }
    return left;
}

ExprPtr Parser::parsePower() {
    ExprPtr base = parseUnary();
    if (!check(TokenKind::Caret)) {
        return base;
    }
    const Token& caret = advance();
    ExprPtr exponent = parsePower();
    return std::make_unique<BinaryExpr>(caret.location, BinaryOp::Power, std::move(base), std::move(exponent));
}

ExprPtr Parser::parseUnary() {
    if (check(TokenKind::Minus) || check(TokenKind::Not)) {
        const Token& opToken = advance();
        UnaryOp op = opToken.is(TokenKind::Minus) ? UnaryOp::Negate : UnaryOp::Not;
        ExprPtr operand = parseUnary();
        return std::make_unique<UnaryExpr>(opToken.location, op, std::move(operand));
    }
    return parseIncrement();
}

ExprPtr Parser::parseIncrement() {
    ExprPtr operand = parsePostfix();
    while (check(TokenKind::PlusPlus) || check(TokenKind::MinusMinus)) {
        const Token& opToken = advance();
        if (!isAssignable(*operand)) {
            reportError(opToken, "'" + opToken.lexeme + "' can only be applied to a variable or an array element");
        }
        PostfixOp op = opToken.is(TokenKind::PlusPlus) ? PostfixOp::Increment : PostfixOp::Decrement;
        operand = std::make_unique<PostfixExpr>(opToken.location, op, std::move(operand));
    }
    return operand;
}

ExprPtr Parser::parsePostfix() {
    ExprPtr expression = parsePrimary();
    while (true) {
        if (check(TokenKind::LeftBracket)) {
            const Token& bracket = advance();
            ExprPtr index = parseExpression();
            expect(TokenKind::RightBracket, "to close the array index");
            expression = std::make_unique<IndexExpr>(bracket.location, std::move(expression), std::move(index));
        } else if (check(TokenKind::LeftParen)) {
            const Token& paren = advance();
            std::vector<ExprPtr> arguments;
            if (!check(TokenKind::RightParen)) {
                arguments = parseExpressionList();
            }
            expect(TokenKind::RightParen, "to close the argument list");
            auto* callee = dynamic_cast<Identifier*>(expression.get());
            if (callee == nullptr) {
                reportError(paren, "only a function name can be called");
                continue;
            }
            std::unique_ptr<Identifier> name(static_cast<Identifier*>(expression.release()));
            SourceLocation location = name->location;
            auto call = std::make_unique<CallExpr>(location, std::move(name));
            call->arguments = std::move(arguments);
            expression = std::move(call);
        } else {
            return expression;
        }
    }
}

ExprPtr Parser::parsePrimary() {
    const Token& token = current();
    switch (token.kind) {
    case TokenKind::Identifier:
        advance();
        return std::make_unique<Identifier>(token.location, token.lexeme);
    case TokenKind::IntegerLiteral:
        advance();
        return std::make_unique<IntegerLiteral>(token.location, token.integerValue);
    case TokenKind::CharLiteral:
        advance();
        return std::make_unique<CharLiteral>(token.location, token.decodedText.empty() ? '\0' : token.decodedText[0]);
    case TokenKind::StringLiteral:
        advance();
        return std::make_unique<StringLiteral>(token.location, token.decodedText);
    case TokenKind::True:
    case TokenKind::False:
        advance();
        return std::make_unique<BooleanLiteral>(token.location, token.is(TokenKind::True));
    case TokenKind::LeftParen: {
        advance();
        ExprPtr inner = parseExpression();
        expect(TokenKind::RightParen, "to close the parenthesis");
        return inner;
    }
    default:
        fail(token, "expected an expression but found " + describeToken(token));
    }
}

std::vector<ExprPtr> Parser::parseExpressionList() {
    std::vector<ExprPtr> expressions;
    expressions.push_back(parseExpression());
    while (accept(TokenKind::Comma)) {
        expressions.push_back(parseExpression());
    }
    return expressions;
}

}
