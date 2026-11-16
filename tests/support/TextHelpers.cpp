#include "support/TextHelpers.hpp"

namespace bmtest {

std::string stripAnsi(const std::string& text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\x1b' && i + 1 < text.size() && text[i + 1] == '[') {
            std::size_t end = text.find('m', i);
            if (end == std::string::npos) {
                break;
            }
            i = end;
            continue;
        }
        out += text[i];
    }
    return out;
}

std::string stripTagsAndUnescape(const std::string& html) {
    std::string out;
    for (std::size_t i = 0; i < html.size(); ++i) {
        if (html[i] == '<') {
            std::size_t end = html.find('>', i);
            if (end == std::string::npos) {
                break;
            }
            i = end;
            continue;
        }
        if (html[i] == '&') {
            std::size_t end = html.find(';', i);
            if (end == std::string::npos) {
                out += html.substr(i);
                break;
            }
            std::string entity = html.substr(i, end - i + 1);
            if (entity == "&amp;") {
                out += '&';
            } else if (entity == "&lt;") {
                out += '<';
            } else if (entity == "&gt;") {
                out += '>';
            } else if (entity == "&quot;") {
                out += '"';
            } else if (entity == "&#39;") {
                out += '\'';
            } else {
                out += entity;
            }
            i = end;
            continue;
        }
        out += html[i];
    }
    return out;
}

bool isValidUtf8(const std::string& text) {
    std::size_t i = 0;
    while (i < text.size()) {
        unsigned char lead = static_cast<unsigned char>(text[i]);
        std::size_t extra = 0;
        if (lead < 0x80) {
            extra = 0;
        } else if ((lead >> 5) == 0x6) {
            extra = 1;
        } else if ((lead >> 4) == 0xE) {
            extra = 2;
        } else if ((lead >> 3) == 0x1E) {
            extra = 3;
        } else {
            return false;
        }
        if (i + extra >= text.size() && extra > 0) {
            return false;
        }
        for (std::size_t k = 1; k <= extra; ++k) {
            if ((static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80) {
                return false;
            }
        }
        i += extra + 1;
    }
    return true;
}

}
