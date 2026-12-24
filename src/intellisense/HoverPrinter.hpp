#pragma once

#include "common/SourceLocation.hpp"
#include "intellisense/Hover.hpp"

#include <iosfwd>
#include <string>

namespace bminor {

void printHover(std::ostream& out, const SourceLocation& cursor, const HoverResult& result);
std::string hoverJson(const SourceLocation& cursor, const HoverResult& result);

}
