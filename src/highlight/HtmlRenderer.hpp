#pragma once

#include "common/Diagnostics.hpp"
#include "common/SourceFile.hpp"
#include "highlight/Highlighter.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace bminor {

std::string htmlClassFor(HighlightClass kind, bool error);
std::string escapeHtml(std::string_view text);
std::string renderHtmlCode(std::string_view text, const std::vector<HighlightSpan>& spans);
std::string renderHtmlPage(const SourceFile& source, const std::vector<HighlightSpan>& spans,
                           const DiagnosticEngine& diagnostics);

}
