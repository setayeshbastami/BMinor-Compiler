#pragma once

#include <cstddef>
#include <memory>
#include <string>

namespace bminor {

struct SourceLocation {
    std::shared_ptr<const std::string> file;
    int line = 1;
    int column = 1;
    std::size_t offset = 0;

    std::string fileName() const;
    std::string lineColumn() const;
    std::string toString() const;
};

}
