#include "framework/TestFramework.hpp"

#include <iostream>

int main(int argc, char** argv) {
    std::vector<std::string> filters(argv + 1, argv + argc);
    return bmtest::runAll(filters, std::cout);
}
