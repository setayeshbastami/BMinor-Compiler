#include "framework/TestFramework.hpp"

#include <cstdio>
#include <exception>

namespace bmtest {

namespace {

struct RunState {
    std::size_t assertions = 0;
    std::vector<std::string> failures;
};

RunState& state() {
    static RunState current;
    return current;
}

bool matchesFilters(const TestCase& test, const std::vector<std::string>& filters) {
    if (filters.empty()) {
        return true;
    }
    std::string name = test.fullName();
    for (const std::string& filter : filters) {
        if (name.find(filter) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}

std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

Registrar::Registrar(const char* suite, const char* name, TestBody body) {
    registry().push_back(TestCase{suite, name, body});
}

bool recordCheck(bool passed, const std::string& message, const char* file, int line) {
    ++state().assertions;
    if (!passed) {
        state().failures.push_back(std::string(file) + ":" + std::to_string(line) + "  " + message);
    }
    return passed;
}

std::string escapeText(std::string_view text) {
    std::string result;
    for (char c : text) {
        unsigned char byte = static_cast<unsigned char>(c);
        switch (c) {
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        case '\\': result += "\\\\"; break;
        case '"': result += "\\\""; break;
        default:
            if (byte < 0x20 || byte == 0x7F) {
                char buffer[8];
                std::snprintf(buffer, sizeof(buffer), "\\x%02X", static_cast<unsigned>(byte));
                result += buffer;
            } else {
                result += c;
            }
        }
    }
    return result;
}

int runAll(const std::vector<std::string>& filters, std::ostream& out) {
    std::size_t run = 0;
    std::size_t failed = 0;
    for (const TestCase& test : registry()) {
        if (!matchesFilters(test, filters)) {
            continue;
        }
        ++run;
        state().failures.clear();
        std::string crash;
        try {
            test.body();
        } catch (const RequireFailed&) {
        } catch (const std::exception& error) {
            crash = std::string("unexpected exception ") + error.what();
        } catch (...) {
            crash = "unexpected unknown exception";
        }
        if (!crash.empty()) {
            state().failures.push_back(crash);
        }
        if (state().failures.empty()) {
            out << "[ PASS ] " << test.fullName() << '\n';
            continue;
        }
        ++failed;
        out << "[ FAIL ] " << test.fullName() << '\n';
        for (const std::string& failure : state().failures) {
            out << "    " << failure << '\n';
        }
    }
    out << '\n'
        << run << " tests run with " << state().assertions << " checks and " << failed << " failed\n";
    if (run == 0) {
        out << "no test matched the given filter\n";
        return 1;
    }
    return failed == 0 ? 0 : 1;
}

}
