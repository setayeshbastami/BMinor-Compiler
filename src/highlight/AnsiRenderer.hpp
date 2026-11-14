#pragma once

#include "highlight/Highlighter.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace bminor {

std::string_view ansiStyle(HighlightClass kind, bool error);
std::string renderAnsi(std::string_view text, const std::vector<HighlightSpan>& spans);

}
