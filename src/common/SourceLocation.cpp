#include "common/SourceLocation.hpp"

namespace bminor {

std::string SourceLocation::fileName() const {
    return file ? *file : std::string("<input>");
}

std::string SourceLocation::lineColumn() const {
    return std::to_string(line) + ":" + std::to_string(column);
}

std::string SourceLocation::toString() const {
    return fileName() + ":" + lineColumn();
}

}
