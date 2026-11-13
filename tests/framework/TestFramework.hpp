#pragma once

#include <cstddef>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace bmtest {

using TestBody = void (*)();

struct TestCase {
    std::string suite;
    std::string name;
    TestBody body;
    std::string fullName() const { return suite + "." + name; }
};

std::vector<TestCase>& registry();

struct Registrar {
    Registrar(const char* suite, const char* name, TestBody body);
};

struct RequireFailed {};

bool recordCheck(bool passed, const std::string& message, const char* file, int line);
std::string escapeText(std::string_view text);
int runAll(const std::vector<std::string>& filters, std::ostream& out);

template <typename T, typename = void>
struct IsStreamable : std::false_type {};

template <typename T>
struct IsStreamable<T, std::void_t<decltype(std::declval<std::ostream&>() << std::declval<const T&>())>>
    : std::true_type {};

template <typename T>
struct IsVector : std::false_type {};

template <typename T, typename A>
struct IsVector<std::vector<T, A>> : std::true_type {};

template <typename T>
std::string show(const T& value) {
    if constexpr (std::is_same_v<T, bool>) {
        return value ? "true" : "false";
    } else if constexpr (std::is_same_v<T, char>) {
        return "'" + escapeText(std::string_view(&value, 1)) + "'";
    } else if constexpr (std::is_convertible_v<const T&, std::string_view>) {
        return "\"" + escapeText(std::string_view(value)) + "\"";
    } else if constexpr (std::is_enum_v<T>) {
        return "enum " + std::to_string(static_cast<long long>(value));
    } else if constexpr (IsVector<T>::value) {
        std::string text = "[";
        for (std::size_t i = 0; i < value.size(); ++i) {
            text += (i == 0 ? "" : ", ") + show(value[i]);
        }
        return text + "]";
    } else if constexpr (IsStreamable<T>::value) {
        std::ostringstream stream;
        stream << value;
        return stream.str();
    } else {
        return "<value>";
    }
}

template <typename A, typename B>
bool checkEqual(const A& actual, const B& expected, const char* actualText, const char* expectedText,
                const char* macro, const char* file, int line) {
    bool passed = actual == expected;
    if (passed) {
        return recordCheck(true, {}, file, line);
    }
    std::string message = std::string(macro) + "(" + std::string(actualText) + ", " + std::string(expectedText) + ")\n" +
                          "      actual   " + show(actual) + "\n" + "      expected " + show(expected);
    return recordCheck(false, message, file, line);
}

inline bool checkTrue(bool condition, const char* text, const char* macro, const char* file, int line) {
    return recordCheck(condition, condition ? std::string() : std::string(macro) + "(" + text + ")", file, line);
}

inline bool checkContains(std::string_view haystack, std::string_view needle, const char* haystackText,
                          const char* file, int line) {
    bool passed = haystack.find(needle) != std::string_view::npos;
    if (passed) {
        return recordCheck(true, {}, file, line);
    }
    std::string message = "CHECK_CONTAINS(" + std::string(haystackText) + ")\n" + "      text    " +
                          show(haystack) + "\n" + "      missing " + show(needle);
    return recordCheck(false, message, file, line);
}

}

#define BMTEST_CONCAT_INNER(a, b) a##b
#define BMTEST_CONCAT(a, b) BMTEST_CONCAT_INNER(a, b)

#define TEST_CASE(suite, name)                                                                         \
    static void BMTEST_CONCAT(bmtestBody, __LINE__)();                                                 \
    static const ::bmtest::Registrar BMTEST_CONCAT(bmtestRegistrar, __LINE__)(                         \
        suite, name, &BMTEST_CONCAT(bmtestBody, __LINE__));                                            \
    static void BMTEST_CONCAT(bmtestBody, __LINE__)()

#define CHECK(expr) ::bmtest::checkTrue(static_cast<bool>(expr), #expr, "CHECK", __FILE__, __LINE__)
#define CHECK_FALSE(expr) ::bmtest::checkTrue(!static_cast<bool>(expr), #expr, "CHECK_FALSE", __FILE__, __LINE__)
#define CHECK_EQ(actual, expected)                                                                     \
    ::bmtest::checkEqual((actual), (expected), #actual, #expected, "CHECK_EQ", __FILE__, __LINE__)
#define CHECK_CONTAINS(text, part) ::bmtest::checkContains((text), (part), #text, __FILE__, __LINE__)

#define REQUIRE(expr)                                                                                  \
    do {                                                                                               \
        if (!::bmtest::checkTrue(static_cast<bool>(expr), #expr, "REQUIRE", __FILE__, __LINE__)) {     \
            throw ::bmtest::RequireFailed{};                                                           \
        }                                                                                              \
    } while (false)

#define REQUIRE_EQ(actual, expected)                                                                   \
    do {                                                                                               \
        if (!::bmtest::checkEqual((actual), (expected), #actual, #expected, "REQUIRE_EQ", __FILE__,    \
                                  __LINE__)) {                                                         \
            throw ::bmtest::RequireFailed{};                                                           \
        }                                                                                              \
    } while (false)
