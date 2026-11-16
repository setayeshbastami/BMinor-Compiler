#pragma once

#include <string>

namespace bmtest {

std::string stripAnsi(const std::string& text);
std::string stripTagsAndUnescape(const std::string& html);
bool isValidUtf8(const std::string& text);

}
