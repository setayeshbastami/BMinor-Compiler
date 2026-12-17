#include "common/Json.hpp"

namespace bminor {

std::string jsonQuote(std::string_view text) {
    static const char* const hexDigits = "0123456789abcdef";
    std::string quoted = "\"";
    for (char c : text) {
        unsigned char byte = static_cast<unsigned char>(c);
        switch (c) {
        case '"':
            quoted += "\\\"";
            break;
        case '\\':
            quoted += "\\\\";
            break;
        case '\n':
            quoted += "\\n";
            break;
        case '\r':
            quoted += "\\r";
            break;
        case '\t':
            quoted += "\\t";
            break;
        default:
            if (byte < 0x20 || byte == 0x7F) {
                quoted += "\\u00";
                quoted += hexDigits[byte >> 4];
                quoted += hexDigits[byte & 0x0F];
            } else {
                quoted += c;
            }
            break;
        }
    }
    quoted += '"';
    return quoted;
}

void JsonWriter::newLine() {
    out_ += '\n';
    out_.append(frames_.size() * 2, ' ');
}

void JsonWriter::beforeValue() {
    if (afterKey_) {
        afterKey_ = false;
        return;
    }
    if (frames_.empty()) {
        return;
    }
    Frame& frame = frames_.back();
    if (frame.count > 0) {
        out_ += ',';
    }
    ++frame.count;
    newLine();
}

void JsonWriter::key(std::string_view name) {
    beforeValue();
    out_ += jsonQuote(name);
    out_ += ": ";
    afterKey_ = true;
}

void JsonWriter::beginObject() {
    beforeValue();
    out_ += '{';
    frames_.push_back(Frame{true, 0});
}

void JsonWriter::endObject() {
    Frame frame = frames_.back();
    frames_.pop_back();
    if (frame.count > 0) {
        newLine();
    }
    out_ += '}';
}

void JsonWriter::beginArray() {
    beforeValue();
    out_ += '[';
    frames_.push_back(Frame{false, 0});
}

void JsonWriter::endArray() {
    Frame frame = frames_.back();
    frames_.pop_back();
    if (frame.count > 0) {
        newLine();
    }
    out_ += ']';
}

void JsonWriter::string(std::string_view text) {
    beforeValue();
    out_ += jsonQuote(text);
}

void JsonWriter::number(std::int64_t value) {
    beforeValue();
    out_ += std::to_string(value);
}

void JsonWriter::boolean(bool value) {
    beforeValue();
    out_ += value ? "true" : "false";
}

void JsonWriter::null() {
    beforeValue();
    out_ += "null";
}

}
