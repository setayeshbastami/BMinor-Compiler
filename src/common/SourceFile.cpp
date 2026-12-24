#include "common/SourceFile.hpp"

#include <fstream>
#include <sstream>

namespace bminor {

SourceFile::SourceFile(std::string name, std::string text)
    : name_(std::make_shared<const std::string>(std::move(name))), text_(std::move(text)) {
    lineStarts_.push_back(0);
    for (std::size_t i = 0; i < text_.size(); ++i) {
        if (text_[i] == '\n') {
            lineStarts_.push_back(i + 1);
        }
    }
}

std::shared_ptr<const SourceFile> SourceFile::fromPath(const std::string& path, std::string& errorMessage) {
    std::ifstream input(path, std::ios::in | std::ios::binary);
    if (!input) {
        errorMessage = "cannot open file '" + path + "'";
        return nullptr;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        errorMessage = "cannot read file '" + path + "'";
        return nullptr;
    }
    return std::make_shared<const SourceFile>(path, buffer.str());
}

std::shared_ptr<const SourceFile> SourceFile::fromString(std::string name, std::string text) {
    return std::make_shared<const SourceFile>(std::move(name), std::move(text));
}

std::string_view SourceFile::lineText(int line) const {
    if (line < 1 || static_cast<std::size_t>(line) > lineStarts_.size()) {
        return {};
    }
    std::size_t begin = lineStarts_[static_cast<std::size_t>(line) - 1];
    std::size_t end = begin;
    while (end < text_.size() && text_[end] != '\n' && text_[end] != '\r') {
        ++end;
    }
    return std::string_view(text_).substr(begin, end - begin);
}

std::optional<std::size_t> SourceFile::offsetAt(int line, int column) const {
    if (line < 1 || static_cast<std::size_t>(line) > lineStarts_.size() || column < 1) {
        return std::nullopt;
    }
    std::string_view text = lineText(line);
    std::size_t index = 0;
    for (int current = 1; current < column; ++current) {
        if (index >= text.size()) {
            return std::nullopt;
        }
        ++index;
        while (index < text.size() && isUtf8Continuation(static_cast<unsigned char>(text[index]))) {
            ++index;
        }
    }
    return lineStarts_[static_cast<std::size_t>(line) - 1] + index;
}

bool isUtf8Continuation(unsigned char byte) {
    return (byte & 0xC0u) == 0x80u;
}

}
