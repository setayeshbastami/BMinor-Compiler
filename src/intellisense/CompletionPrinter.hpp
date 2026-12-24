#pragma once

#include "common/SourceLocation.hpp"
#include "intellisense/Completion.hpp"

#include <iosfwd>
#include <string>

namespace bminor {

std::string describeContext(const CompletionContext& context);
void printCompletion(std::ostream& out, const SourceLocation& cursor, const CompletionResult& result);
std::string completionJson(const SourceLocation& cursor, const CompletionResult& result);

}
