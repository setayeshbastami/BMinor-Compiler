#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

std::string jsonQuote(std::string_view text);

class JsonWriter {
public:
    void beginObject();
    void endObject();
    void beginArray();
    void endArray();
    void key(std::string_view name);
    void string(std::string_view text);
    void number(std::int64_t value);
    void boolean(bool value);
    void null();

    const std::string& text() const { return out_; }

private:
    struct Frame {
        bool isObject;
        std::size_t count;
    };

    void beforeValue();
    void newLine();

    std::string out_;
    std::vector<Frame> frames_;
    bool afterKey_ = false;
};

}
