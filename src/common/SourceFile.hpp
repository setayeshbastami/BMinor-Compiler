#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

class SourceFile {
public:
    SourceFile(std::string name, std::string text);

    static std::shared_ptr<const SourceFile> fromPath(const std::string& path, std::string& errorMessage);
    static std::shared_ptr<const SourceFile> fromString(std::string name, std::string text);

    const std::string& name() const { return *name_; }
    const std::shared_ptr<const std::string>& sharedName() const { return name_; }
    const std::string& text() const { return text_; }
    std::size_t lineCount() const { return lineStarts_.size(); }
    std::string_view lineText(int line) const;
    std::optional<std::size_t> offsetAt(int line, int column) const;

private:
    std::shared_ptr<const std::string> name_;
    std::string text_;
    std::vector<std::size_t> lineStarts_;
};

bool isUtf8Continuation(unsigned char byte);

}
