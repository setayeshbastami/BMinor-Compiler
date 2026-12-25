#include "parser/Parser.hpp"

#include <functional>

namespace bminor {

namespace {

std::string expectedText(TokenKind kind) {
    if (kind == TokenKind::Identifier) {
        return "a name";
    }
    return "'" + std::string(tokenSpelling(kind)) + "'";
}

bool isClosingDelimiter(TokenKind kind) {
    return kind == TokenKind::RightParen || kind == TokenKind::RightBracket || kind == TokenKind::RightBrace ||
           kind == TokenKind::Semicolon;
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
    bool previousHadLexicalError = false;
    for (const Token& token : tokens) {
        if (token.isTrivia()) {
            continue;
        }
        if (token.is(TokenKind::Invalid)) {
            previousHadLexicalError = true;
            continue;
        }
        tokens_.push_back(token);
        followsLexicalError_.push_back(previousHadLexicalError);
        previousHadLexicalError = token.malformed;
    }
    if (tokens_.empty() || !tokens_.back().is(TokenKind::EndOfFile)) {
        Token end;
        end.kind = TokenKind::EndOfFile;
        if (!tokens.empty()) {
            end.location = tokens.back().location;
        }
        tokens_.push_back(end);
        followsLexicalError_.push_back(previousHadLexicalError);
    }
}

bool Parser::followsLexicalError(const Token& token) const {
    std::less<const Token*> before;
    if (tokens_.empty() || before(&token, tokens_.data()) || !before(&token, tokens_.data() + tokens_.size())) {
        return false;
    }
    return followsLexicalError_[static_cast<std::size_t>(&token - tokens_.data())];
}

const Token& Parser::peekToken(std::size_t ahead) const {
    std::size_t index = position_ + ahead;
    return index < tokens_.size() ? tokens_[index] : tokens_.back();
}

Parser::NestingGuard::NestingGuard(Parser& parser) : parser_(parser) {
    if (parser_.depth_ >= maxNesting) {
        parser_.fail(parser_.current(), "nesting-too-deep", "the program is nested too deeply, the limit is " +
                                            std::to_string(maxNesting) + " levels");
    }
    ++parser_.depth_;
}

Parser::NestingGuard::~NestingGuard() {
    --parser_.depth_;
}

void Parser::checkChainLength(std::size_t length) {
    if (depth_ + length > maxNesting) {
        fail(current(), "expression-too-long", "the expression is too long, the limit is " + std::to_string(maxNesting) +
                            " operators in one chain");
    }
}

bool Parser::atDeclarationStart() const {
    return check(TokenKind::Identifier) && peekToken(1).is(TokenKind::Colon);
}

const Token& Parser::advance() {
    const Token& token = tokens_[position_];
    if (!token.is(TokenKind::EndOfFile)) {
        ++position_;
    }
    panicking_ = false;
    return token;
}

void Parser::skipToken() {
    if (!check(TokenKind::EndOfFile)) {
        ++position_;
    }
}

void Parser::synchronizeStatement() {
    while (!check(TokenKind::EndOfFile)) {
        switch (current().kind) {
        case TokenKind::Semicolon:
            skipToken();
            return;
        case TokenKind::RightBrace:
        case TokenKind::LeftBrace:
        case TokenKind::KwIf:
        case TokenKind::KwElse:
        case TokenKind::KwFor:
        case TokenKind::KwPrint:
        case TokenKind::KwReturn:
        case TokenKind::KwWhile:
            return;
        default:
            break;
        }
        if (atDeclarationStart()) {
            return;
        }
        skipToken();
    }
}

void Parser::recoverInsideHeader(std::size_t semicolonsAllowed) {
    std::size_t parenDepth = 1;
    while (!check(TokenKind::EndOfFile)) {
        switch (current().kind) {
        case TokenKind::LeftParen:
            ++parenDepth;
            break;
        case TokenKind::RightParen:
            skipToken();
            if (--parenDepth == 0) {
                return;
            }
            continue;
        case TokenKind::Semicolon:
            if (semicolonsAllowed == 0) {
                return;
            }
            --semicolonsAllowed;
            break;
        case TokenKind::LeftBrace:
        case TokenKind::RightBrace:
        case TokenKind::KwIf:
        case TokenKind::KwElse:
        case TokenKind::KwFor:
        case TokenKind::KwPrint:
        case TokenKind::KwReturn:
        case TokenKind::KwWhile:
            return;
        default:
            break;
        }
        skipToken();
    }
}

void Parser::recoverVariable(VarDecl& variable, bool topLevel) {
    variable.initializer = nullptr;
    if (topLevel) {
        synchronizeDeclaration();
    } else {
        synchronizeStatement();
    }
    const Token& previous = tokens_[position_ - 1];
    variable.recoveredAt = previous.is(TokenKind::Semicolon) ? previous.location.offset : current().location.offset - 1;
}

void Parser::recoverReturnType(FuncDecl& function) {
    function.hasBrokenHeader = true;
    while (check(TokenKind::Identifier) || check(TokenKind::RightBracket) || isTypeKeyword(current().kind)) {
        if (atDeclarationStart()) {
            return;
        }
        skipToken();
    }
}

void Parser::keepParameterNames(FuncDecl& function, std::size_t headerStart) {
    std::size_t known = function.params.size();
    for (std::size_t i = headerStart; i + 1 < position_; ++i) {
        const Token& next = tokens_[i + 1];
        if (!tokens_[i].is(TokenKind::Identifier) || !(next.is(TokenKind::Colon) || isTypeKeyword(next.kind))) {
            continue;
        }
        if (known > 0) {
            --known;
        } else {
            function.params.push_back(std::make_unique<Param>(tokens_[i].location, tokens_[i].lexeme));
        }
    }
}

bool Parser::atDeclarationBoundary() const {
    if (!atDeclarationStart()) {
        return false;
    }
    if (position_ == 0) {
        return true;
    }
    const Token& previous = tokens_[position_ - 1];
    return previous.is(TokenKind::Semicolon) || previous.is(TokenKind::RightBrace) ||
           previous.location.line < current().location.line;
}

void Parser::synchronizeDeclaration() {
    std::size_t braceDepth = 0;
    while (!check(TokenKind::EndOfFile)) {
        if (braceDepth == 0 && atDeclarationBoundary()) {
            return;
        }
        if (check(TokenKind::LeftBrace)) {
            ++braceDepth;
        } else if (check(TokenKind::RightBrace) && braceDepth > 0) {
            --braceDepth;
        }
        skipToken();
    }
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
    std::string code = isClosingDelimiter(kind) ? "missing-delimiter" : "unexpected-token";
    if (kind == TokenKind::Semicolon && position_ > 0 &&
        tokens_[position_ - 1].location.line < current().location.line) {
        reportError(current(), code, message);
        panicking_ = true;
        return tokens_[position_ - 1];
    }
    fail(current(), code, message);
}

void Parser::reportError(const Token& at, const std::string& code, const std::string& message) {
    if (panicking_ || followsLexicalError(at)) {
        return;
    }
    diagnostics_.report(DiagnosticKind::SyntaxError, code, at.location, at.length(), message);
    if (!at.is(TokenKind::EndOfFile)) {
        errorTokenOffsets_.push_back(at.location.offset);
    }
}

void Parser::fail(const Token& at, const std::string& code, const std::string& message) {
    reportError(at, code, message);
    panicking_ = true;
    throw ParseFailure{};
}

template <typename Expression>
std::unique_ptr<Expression> Parser::measured(std::unique_ptr<Expression> expression) const {
    expression->length = tokens_[position_ - 1].endOffset() - expression->location.offset;
    return expression;
}

std::unique_ptr<Program> Parser::parseProgram() {
    auto program = std::make_unique<Program>(tokens_.front().location);
    while (!check(TokenKind::EndOfFile)) {
        std::size_t startPosition = position_;
        try {
            program->declarations.push_back(parseDeclaration(true));
        } catch (const ParseFailure&) {
            synchronizeDeclaration();
            if (position_ == startPosition) {
                skipToken();
            }
        }
    }
    return program;
}

DeclPtr Parser::parseDeclaration(bool topLevel) {
    if (!check(TokenKind::Identifier)) {
        fail(current(), "unexpected-token", "expected a declaration but found " + describeToken(current()));
    }
    const Token& nameToken = advance();
    expect(TokenKind::Colon, "after the name in a declaration");
    if (check(TokenKind::KwFunction)) {
        return parseFunctionRest(nameToken, topLevel);
    }
    return parseVariableRest(nameToken, topLevel);
}

std::unique_ptr<FuncDecl> Parser::parseFunctionRest(const Token& nameToken, bool topLevel) {
    advance();
    auto function = std::make_unique<FuncDecl>(nameToken.location, nameToken.lexeme);
    try {
        function->returnType = parseType();
    } catch (const ParseFailure&) {
        recoverReturnType(*function);
    }
    expect(TokenKind::LeftParen, "after the return type");
    std::size_t headerStart = position_;
    try {
        if (!check(TokenKind::RightParen)) {
            function->params.push_back(parseParam());
            while (accept(TokenKind::Comma)) {
                function->params.push_back(parseParam());
            }
        }
        expect(TokenKind::RightParen, "to close the parameter list");
    } catch (const ParseFailure&) {
        function->hasBrokenHeader = true;
        recoverInsideHeader(0);
        keepParameterNames(*function, headerStart);
    }

    if (check(TokenKind::Assign)) {
        const Token& equals = advance();
        if (!topLevel) {
            reportError(equals, "nested-function", "function definitions cannot be nested inside a block");
        }
        function->body = parseBlock();
    } else if (check(TokenKind::LeftBrace)) {
        reportError(current(), "unexpected-token", "expected '=' before the body of function '" + function->name + "'");
        function->body = parseBlock();
    } else if (!accept(TokenKind::Semicolon)) {
        fail(current(), "unexpected-token", "expected '=' or ';' after the function header but found " + describeToken(current()));
    }
    return function;
}

std::unique_ptr<VarDecl> Parser::parseVariableRest(const Token& nameToken, bool topLevel) {
    auto variable = std::make_unique<VarDecl>(nameToken.location, nameToken.lexeme);
    try {
        variable->declaredType = parseType();
        if (accept(TokenKind::Assign)) {
            variable->initializer = parseInitializer();
        }
        expect(TokenKind::Semicolon, "after the variable declaration");
    } catch (const ParseFailure&) {
        recoverVariable(*variable, topLevel);
    }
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
    NestingGuard guard(*this);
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
    fail(current(), "unexpected-token", "expected a type but found " + describeToken(current()));
}

ExprPtr Parser::parseInitializer() {
    NestingGuard guard(*this);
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
    return measured(std::move(list));
}

StmtPtr Parser::parseStatementOrRecover() {
    std::size_t startPosition = position_;
    try {
        return parseStatement();
    } catch (const ParseFailure&) {
        synchronizeStatement();
        if (position_ == startPosition) {
            skipToken();
        }
        return nullptr;
    }
}

StmtPtr Parser::parseStatement() {
    NestingGuard guard(*this);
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
    case TokenKind::KwWhile:
        return parseWhile();
    case TokenKind::KwElse: {
        bool recovering = panicking_;
        const Token& keyword = advance();
        if (!recovering) {
            reportError(keyword, "else-without-if", "'else' without a matching 'if'");
        }
        return parseStatement();
    }
    default:
        break;
    }
    if (atDeclarationStart()) {
        SourceLocation location = current().location;
        return std::make_unique<DeclStmt>(location, parseDeclaration(false));
    }
    return parseExpressionStatement();
}

StmtPtr Parser::parseIf() {
    const Token& keyword = advance();
    auto statement = std::make_unique<IfStmt>(keyword.location);
    expect(TokenKind::LeftParen, "after 'if'");
    try {
        statement->condition = parseExpression();
        expect(TokenKind::RightParen, "after the if condition");
    } catch (const ParseFailure&) {
        recoverInsideHeader(0);
    }
    if (check(TokenKind::KwElse)) {
        fail(current(), "unexpected-token", "expected a statement before 'else'");
    }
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
    std::size_t semicolonsLeft = 2;
    try {
        if (!check(TokenKind::Semicolon)) {
            statement->init = parseExpression();
        }
        expect(TokenKind::Semicolon, "after the loop initializer");
        --semicolonsLeft;
        if (!check(TokenKind::Semicolon)) {
            statement->condition = parseExpression();
        }
        expect(TokenKind::Semicolon, "after the loop condition");
        --semicolonsLeft;
        if (!check(TokenKind::RightParen)) {
            statement->step = parseExpression();
        }
        expect(TokenKind::RightParen, "to close the for header");
    } catch (const ParseFailure&) {
        recoverInsideHeader(semicolonsLeft);
    }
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

StmtPtr Parser::parseWhile() {
    const Token& keyword = advance();
    reportError(keyword, "unsupported-while", "B-Minor has no while loop, write it as for (; condition ;) instead");
    auto statement = std::make_unique<ForStmt>(keyword.location);
    expect(TokenKind::LeftParen, "after 'while'");
    try {
        statement->condition = parseExpression();
        expect(TokenKind::RightParen, "after the loop condition");
    } catch (const ParseFailure&) {
        recoverInsideHeader(0);
    }
    statement->body = parseStatement();
    return statement;
}

std::unique_ptr<BlockStmt> Parser::parseBlock() {
    const Token& brace = expect(TokenKind::LeftBrace, "to start a block");
    auto block = std::make_unique<BlockStmt>(brace.location);
    while (!check(TokenKind::RightBrace) && !check(TokenKind::EndOfFile)) {
        if (StmtPtr statement = parseStatementOrRecover()) {
            block->statements.push_back(std::move(statement));
        }
    }
    block->endLocation = current().location;
    if (!accept(TokenKind::RightBrace)) {
        reportError(current(), "missing-delimiter",
                    "expected '}' to close the block that starts at " + brace.location.lineColumn() +
                        " but found end of file");
    }
    return block;
}

StmtPtr Parser::parseExpressionStatement() {
    SourceLocation location = current().location;
    ExprPtr expression = parseExpression();
    expect(TokenKind::Semicolon, "after the expression");
    return std::make_unique<ExprStmt>(location, std::move(expression));
}

ExprPtr Parser::parseExpression() {
    NestingGuard guard(*this);
    return parseAssignment();
}

ExprPtr Parser::parseAssignment() {
    SourceLocation start = current().location;
    ExprPtr target = parseLogicalOr();
    if (!check(TokenKind::Assign)) {
        return target;
    }
    const Token& equals = advance();
    if (!isAssignable(*target)) {
        reportError(equals, "invalid-assignment-target", "the left side of '=' must be a variable or an array element");
    }
    NestingGuard guard(*this);
    ExprPtr value = parseAssignment();
    return measured(std::make_unique<AssignExpr>(start, equals.location, std::move(target), std::move(value)));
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

ExprPtr Parser::parseLeftAssociative(OperandParser operand,
                                     std::initializer_list<std::pair<TokenKind, BinaryOp>> operators) {
    SourceLocation start = current().location;
    ExprPtr left = (this->*operand)();
    std::size_t chainLength = 0;
    while (auto op = currentBinaryOp(operators)) {
        checkChainLength(++chainLength);
        const Token& opToken = advance();
        ExprPtr right = (this->*operand)();
        left = measured(
            std::make_unique<BinaryExpr>(start, opToken.location, *op, std::move(left), std::move(right)));
    }
    return left;
}

ExprPtr Parser::parseLogicalOr() {
    return parseLeftAssociative(&Parser::parseLogicalAnd, {{TokenKind::OrOr, BinaryOp::Or}});
}

ExprPtr Parser::parseLogicalAnd() {
    return parseLeftAssociative(&Parser::parseEquality, {{TokenKind::AndAnd, BinaryOp::And}});
}

ExprPtr Parser::parseEquality() {
    return parseLeftAssociative(&Parser::parseRelational,
                                {{TokenKind::EqualEqual, BinaryOp::Equal}, {TokenKind::NotEqual, BinaryOp::NotEqual}});
}

ExprPtr Parser::parseRelational() {
    return parseLeftAssociative(&Parser::parseAdditive, {{TokenKind::Less, BinaryOp::Less},
                                                         {TokenKind::LessEqual, BinaryOp::LessEqual},
                                                         {TokenKind::Greater, BinaryOp::Greater},
                                                         {TokenKind::GreaterEqual, BinaryOp::GreaterEqual}});
}

ExprPtr Parser::parseAdditive() {
    return parseLeftAssociative(&Parser::parseTerm,
                                {{TokenKind::Plus, BinaryOp::Add}, {TokenKind::Minus, BinaryOp::Subtract}});
}

ExprPtr Parser::parseTerm() {
    return parseLeftAssociative(&Parser::parsePower, {{TokenKind::Star, BinaryOp::Multiply},
                                                      {TokenKind::Slash, BinaryOp::Divide},
                                                      {TokenKind::Percent, BinaryOp::Modulo}});
}

ExprPtr Parser::parsePower() {
    SourceLocation start = current().location;
    ExprPtr base = parseUnary();
    if (!check(TokenKind::Caret)) {
        return base;
    }
    const Token& caret = advance();
    NestingGuard guard(*this);
    ExprPtr exponent = parsePower();
    return measured(std::make_unique<BinaryExpr>(start, caret.location, BinaryOp::Power, std::move(base),
                                                 std::move(exponent)));
}

ExprPtr Parser::parseUnary() {
    if (check(TokenKind::Minus) || check(TokenKind::Not)) {
        const Token& opToken = advance();
        UnaryOp op = opToken.is(TokenKind::Minus) ? UnaryOp::Negate : UnaryOp::Not;
        NestingGuard guard(*this);
        ExprPtr operand = parseUnary();
        return measured(std::make_unique<UnaryExpr>(opToken.location, op, std::move(operand)));
    }
    return parsePostfix();
}

ExprPtr Parser::parsePostfix() {
    SourceLocation start = current().location;
    ExprPtr expression = parsePrimary();
    std::size_t chainLength = 0;
    while (true) {
        if (check(TokenKind::LeftBracket) || check(TokenKind::LeftParen) || check(TokenKind::PlusPlus) ||
            check(TokenKind::MinusMinus)) {
            checkChainLength(++chainLength);
        }
        if (check(TokenKind::PlusPlus) || check(TokenKind::MinusMinus)) {
            const Token& opToken = advance();
            if (!isAssignable(*expression)) {
                reportError(opToken, "invalid-increment-target", "'" + opToken.lexeme + "' can only be applied to a variable or an array element");
            }
            PostfixOp op = opToken.is(TokenKind::PlusPlus) ? PostfixOp::Increment : PostfixOp::Decrement;
            expression = measured(std::make_unique<PostfixExpr>(start, opToken.location, op, std::move(expression)));
        } else if (check(TokenKind::LeftBracket)) {
            const Token& bracket = advance();
            ExprPtr index = parseExpression();
            expect(TokenKind::RightBracket, "to close the array index");
            expression = measured(
                std::make_unique<IndexExpr>(start, bracket.location, std::move(expression), std::move(index)));
        } else if (check(TokenKind::LeftParen)) {
            const Token& paren = advance();
            std::vector<ExprPtr> arguments;
            if (!check(TokenKind::RightParen)) {
                arguments = parseExpressionList();
            }
            expect(TokenKind::RightParen, "to close the argument list");
            auto* callee = dynamic_cast<Identifier*>(expression.get());
            if (callee == nullptr) {
                reportError(paren, "invalid-call-target", "only a function name can be called");
                continue;
            }
            std::unique_ptr<Identifier> name(static_cast<Identifier*>(expression.release()));
            auto call = std::make_unique<CallExpr>(start, std::move(name));
            call->arguments = std::move(arguments);
            expression = measured(std::move(call));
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
        return measured(std::make_unique<Identifier>(token.location, token.lexeme));
    case TokenKind::IntegerLiteral:
        advance();
        return measured(std::make_unique<IntegerLiteral>(token.location, token.integerValue));
    case TokenKind::CharLiteral:
        advance();
        return measured(std::make_unique<CharLiteral>(
            token.location, token.decodedText.empty() ? '\0' : token.decodedText[0]));
    case TokenKind::StringLiteral:
        advance();
        return measured(std::make_unique<StringLiteral>(token.location, token.decodedText));
    case TokenKind::True:
    case TokenKind::False:
        advance();
        return measured(std::make_unique<BooleanLiteral>(token.location, token.is(TokenKind::True)));
    case TokenKind::LeftParen: {
        advance();
        ExprPtr inner = parseExpression();
        expect(TokenKind::RightParen, "to close the parenthesis");
        return inner;
    }
    default:
        fail(token, "unexpected-token", "expected an expression but found " + describeToken(token));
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
