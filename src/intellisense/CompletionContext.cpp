#include "intellisense/CompletionContext.hpp"

namespace bminor {

namespace {

using Source = Expectation::Source;

enum class FrameKind { Block, Initializer, Call, Parameters, Condition, ForHeader, Group, Index, ArraySize };

struct Frame {
    FrameKind kind = FrameKind::Group;
    std::size_t open = 0;
    std::size_t separators = 0;
    TypeRef elementType;
};

bool isWord(const Token& token) {
    if (token.lexeme.empty()) {
        return false;
    }
    char first = token.lexeme[0];
    return first == '_' || (first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z');
}

bool cursorIsInside(const Token& token, std::size_t offset) {
    switch (token.kind) {
    case TokenKind::BlockComment:
    case TokenKind::StringLiteral:
    case TokenKind::CharLiteral:
        return offset < token.endOffset() || (token.malformed && offset == token.endOffset());
    case TokenKind::LineComment:
    case TokenKind::IntegerLiteral:
        return offset <= token.endOffset();
    default:
        return false;
    }
}

TypeRef typeOfKeyword(TokenKind kind) {
    switch (kind) {
    case TokenKind::KwInteger:
        return integerType();
    case TokenKind::KwBoolean:
        return booleanType();
    case TokenKind::KwChar:
        return charType();
    case TokenKind::KwString:
        return stringType();
    default:
        return nullptr;
    }
}

bool isParenthesis(FrameKind kind) {
    return kind == FrameKind::Call || kind == FrameKind::Parameters || kind == FrameKind::Condition ||
           kind == FrameKind::ForHeader || kind == FrameKind::Group;
}

bool isBracket(FrameKind kind) {
    return kind == FrameKind::Index || kind == FrameKind::ArraySize;
}

bool isBrace(FrameKind kind) {
    return kind == FrameKind::Block || kind == FrameKind::Initializer;
}

Expectation known(TypeRef type) {
    Expectation expected;
    if (type != nullptr) {
        expected.source = Source::KnownType;
        expected.type = std::move(type);
    }
    return expected;
}

class ContextFinder {
public:
    explicit ContextFinder(std::vector<Token> tokensBefore) : tokens_(std::move(tokensBefore)) {
        for (std::size_t i = 0; i < tokens_.size(); ++i) {
            follow(i);
        }
    }

    void describe(CompletionContext& context) const {
        if (tokens_.empty()) {
            return;
        }
        TokenKind last = tokens_.back().kind;
        if (last == TokenKind::Colon || last == TokenKind::KwFunction ||
            (last == TokenKind::RightBracket && lastClosed_ == FrameKind::ArraySize)) {
            context.kind = ContextKind::Type;
            context.typePlace = typePlaceAfter(last);
            return;
        }
        if (!insideBlock()) {
            return;
        }
        if (startsStatement(last)) {
            context.kind = ContextKind::Statement;
            return;
        }
        if (startsExpression(last)) {
            context.expected = expectationAfter(last);
            bool isArgument = context.expected.source == Source::Argument;
            context.kind = isArgument ? ContextKind::Argument : ContextKind::Expression;
        }
    }

private:
    bool previousIs(std::size_t index, TokenKind kind) const {
        return index > 0 && tokens_[index - 1].is(kind);
    }

    bool inside(FrameKind kind) const { return !frames_.empty() && frames_.back().kind == kind; }

    bool insideBlock() const {
        for (const Frame& frame : frames_) {
            if (frame.kind == FrameKind::Block) {
                return true;
            }
        }
        return false;
    }

    void open(std::size_t index, FrameKind kind, TypeRef elementType = nullptr) {
        Frame frame;
        frame.kind = kind;
        frame.open = index;
        frame.elementType = std::move(elementType);
        frames_.push_back(std::move(frame));
    }

    void openBrace(std::size_t index) {
        bool nested = previousIs(index, TokenKind::LeftBrace) || previousIs(index, TokenKind::Comma);
        if (nested && inside(FrameKind::Initializer)) {
            open(index, FrameKind::Initializer, frames_.back().elementType);
        } else if (previousIs(index, TokenKind::Assign) && index > 1 && isTypeKeyword(tokens_[index - 2].kind)) {
            open(index, FrameKind::Initializer, typeOfKeyword(tokens_[index - 2].kind));
        } else {
            open(index, FrameKind::Block);
        }
    }

    void openParenthesis(std::size_t index) {
        if (previousIs(index, TokenKind::Identifier)) {
            open(index, FrameKind::Call);
        } else if (previousIs(index, TokenKind::KwIf) || previousIs(index, TokenKind::KwWhile)) {
            open(index, FrameKind::Condition);
        } else if (previousIs(index, TokenKind::KwFor)) {
            open(index, FrameKind::ForHeader);
        } else if (index > 0 && isTypeKeyword(tokens_[index - 1].kind)) {
            open(index, FrameKind::Parameters);
        } else {
            open(index, FrameKind::Group);
        }
    }

    void close(bool (*matches)(FrameKind)) {
        std::size_t position = frames_.size();
        while (position > 0) {
            const Frame& frame = frames_[position - 1];
            if (matches(frame.kind)) {
                lastClosed_ = frame.kind;
                frames_.resize(position - 1);
                return;
            }
            if (frame.kind == FrameKind::Block) {
                break;
            }
            --position;
        }
        lastClosed_ = FrameKind::Group;
    }

    void endStatement() {
        while (!frames_.empty() && frames_.back().kind != FrameKind::Block) {
            Frame& frame = frames_.back();
            if (frame.kind == FrameKind::ForHeader && frame.separators < 2) {
                ++frame.separators;
                return;
            }
            frames_.pop_back();
        }
    }

    void follow(std::size_t index) {
        switch (tokens_[index].kind) {
        case TokenKind::LeftBrace:
            openBrace(index);
            break;
        case TokenKind::LeftParen:
            openParenthesis(index);
            break;
        case TokenKind::LeftBracket:
            open(index, previousIs(index, TokenKind::KwArray) ? FrameKind::ArraySize : FrameKind::Index);
            break;
        case TokenKind::RightBrace:
            close(isBrace);
            break;
        case TokenKind::RightParen:
            close(isParenthesis);
            break;
        case TokenKind::RightBracket:
            close(isBracket);
            break;
        case TokenKind::Semicolon:
            endStatement();
            break;
        case TokenKind::Comma:
            if (!frames_.empty() && frames_.back().kind != FrameKind::ForHeader) {
                ++frames_.back().separators;
            }
            break;
        default:
            break;
        }
    }

    TypePlace typePlaceAfter(TokenKind last) const {
        if (last == TokenKind::KwFunction) {
            return TypePlace::Return;
        }
        if (last == TokenKind::RightBracket) {
            return TypePlace::Element;
        }
        return inside(FrameKind::Parameters) ? TypePlace::Parameter : TypePlace::Declaration;
    }

    bool startsStatement(TokenKind last) const {
        switch (last) {
        case TokenKind::Semicolon:
            return !inside(FrameKind::ForHeader);
        case TokenKind::LeftBrace:
        case TokenKind::RightBrace:
            return !inside(FrameKind::Initializer) && (last == TokenKind::LeftBrace || lastClosed_ == FrameKind::Block);
        case TokenKind::RightParen:
            return lastClosed_ == FrameKind::Condition || lastClosed_ == FrameKind::ForHeader;
        case TokenKind::KwElse:
            return true;
        default:
            return false;
        }
    }

    bool startsExpression(TokenKind last) const {
        switch (last) {
        case TokenKind::Semicolon:
            return inside(FrameKind::ForHeader);
        case TokenKind::LeftBrace:
            return inside(FrameKind::Initializer);
        case TokenKind::LeftParen:
        case TokenKind::Comma:
            return !inside(FrameKind::Parameters);
        case TokenKind::LeftBracket:
            return inside(FrameKind::Index);
        case TokenKind::Assign:
            return !assignsWholeValue();
        case TokenKind::KwReturn:
        case TokenKind::KwPrint:
        case TokenKind::Plus:
        case TokenKind::Minus:
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::Percent:
        case TokenKind::Caret:
        case TokenKind::Not:
        case TokenKind::Less:
        case TokenKind::LessEqual:
        case TokenKind::Greater:
        case TokenKind::GreaterEqual:
        case TokenKind::EqualEqual:
        case TokenKind::NotEqual:
        case TokenKind::AndAnd:
        case TokenKind::OrOr:
            return true;
        default:
            return false;
        }
    }

    bool assignsWholeValue() const {
        std::size_t equals = tokens_.size() - 1;
        if (previousIs(equals, TokenKind::RightParen)) {
            return true;
        }
        bool declares = equals > 0 && isTypeKeyword(tokens_[equals - 1].kind);
        return declares && previousIs(equals - 1, TokenKind::RightBracket);
    }

    Expectation expectationAfter(TokenKind last) const {
        switch (last) {
        case TokenKind::Semicolon:
            return frames_.back().separators == 1 ? known(booleanType()) : Expectation{};
        case TokenKind::LeftBrace:
            return known(frames_.back().elementType);
        case TokenKind::LeftParen:
        case TokenKind::Comma:
            return expectationInFrame();
        case TokenKind::Assign:
            return assignedType();
        case TokenKind::KwReturn: {
            Expectation expected;
            expected.source = Source::Return;
            return expected;
        }
        case TokenKind::Not:
        case TokenKind::AndAnd:
        case TokenKind::OrOr:
            return known(booleanType());
        case TokenKind::KwPrint:
        case TokenKind::EqualEqual:
        case TokenKind::NotEqual:
            return Expectation{};
        default:
            return known(integerType());
        }
    }

    Expectation expectationInFrame() const {
        if (frames_.empty()) {
            return Expectation{};
        }
        const Frame& frame = frames_.back();
        if (frame.kind == FrameKind::Call) {
            Expectation expected;
            expected.source = Source::Argument;
            expected.name = tokens_[frame.open - 1].lexeme;
            expected.number = frame.separators;
            return expected;
        }
        if (frame.kind == FrameKind::Condition) {
            return known(booleanType());
        }
        return known(frame.elementType);
    }

    Expectation assignedType() const {
        std::size_t end = tokens_.size() - 1;
        if (end > 0 && isTypeKeyword(tokens_[end - 1].kind)) {
            return known(typeOfKeyword(tokens_[end - 1].kind));
        }
        Expectation expected;
        while (previousIs(end, TokenKind::RightBracket)) {
            std::size_t depth = 0;
            do {
                --end;
                if (tokens_[end].is(TokenKind::RightBracket)) {
                    ++depth;
                } else if (tokens_[end].is(TokenKind::LeftBracket)) {
                    --depth;
                }
            } while (depth > 0 && end > 0);
            ++expected.number;
        }
        if (previousIs(end, TokenKind::Identifier)) {
            expected.source = Source::Variable;
            expected.name = tokens_[end - 1].lexeme;
        }
        return expected;
    }

    std::vector<Token> tokens_;
    std::vector<Frame> frames_;
    FrameKind lastClosed_ = FrameKind::Group;
};

}

CompletionContext completionContextAt(const std::vector<Token>& tokens, std::size_t offset) {
    CompletionContext context;
    context.offset = offset;
    std::vector<Token> before;
    bool typingWord = false;
    for (const Token& token : tokens) {
        if (token.is(TokenKind::EndOfFile)) {
            break;
        }
        if (typingWord || token.location.offset >= offset) {
            if (token.isTrivia()) {
                continue;
            }
            if (typingWord && token.is(TokenKind::Colon)) {
                return context;
            }
            break;
        }
        if (cursorIsInside(token, offset)) {
            return context;
        }
        if (isWord(token) && offset <= token.endOffset()) {
            context.prefix = token.lexeme.substr(0, offset - token.location.offset);
            typingWord = true;
        } else if (!token.isTrivia() && !token.is(TokenKind::Invalid)) {
            before.push_back(token);
        }
    }
    ContextFinder(std::move(before)).describe(context);
    return context;
}

}
