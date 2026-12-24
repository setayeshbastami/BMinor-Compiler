#pragma once

#include "lexer/Token.hpp"
#include "semantic/Type.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace bminor {

enum class ContextKind { None, Statement, Expression, Argument, Type };

enum class TypePlace { Declaration, Parameter, Return, Element };

struct Expectation {
    enum class Source { Nothing, KnownType, Argument, Variable, Return };

    Source source = Source::Nothing;
    TypeRef type;
    std::string name;
    std::size_t number = 0;
};

struct CompletionContext {
    ContextKind kind = ContextKind::None;
    TypePlace typePlace = TypePlace::Declaration;
    Expectation expected;
    std::string prefix;
    std::size_t offset = 0;
};

CompletionContext completionContextAt(const std::vector<Token>& tokens, std::size_t offset);

}
