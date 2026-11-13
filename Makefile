CXX := $(shell command -v g++ 2>/dev/null || command -v clang++ 2>/dev/null || echo c++)
CXXSTD := -std=c++17
WARNINGS := -Wall -Wextra -Wpedantic -Wshadow -Wconversion
CXXFLAGS ?= -O2
CPPFLAGS += -Isrc -MMD -MP

BUILD_DIR := build

LIB_SOURCES := $(filter-out src/driver/main.cpp,$(wildcard src/*/*.cpp))
APP_SOURCES := src/driver/main.cpp
TEST_SOURCES := $(wildcard tests/*.cpp tests/*/*.cpp)

LIB_OBJECTS := $(LIB_SOURCES:%.cpp=$(BUILD_DIR)/%.o)
APP_OBJECTS := $(APP_SOURCES:%.cpp=$(BUILD_DIR)/%.o)
TEST_OBJECTS := $(TEST_SOURCES:%.cpp=$(BUILD_DIR)/%.o)

APP := $(BUILD_DIR)/bminor
TEST_APP := $(BUILD_DIR)/bminor_tests

.PHONY: all tests test clean

all: $(APP)

$(APP): $(LIB_OBJECTS) $(APP_OBJECTS)
	$(CXX) $(CXXSTD) $(CXXFLAGS) $^ -o $@

tests: $(TEST_APP)

$(TEST_APP): $(LIB_OBJECTS) $(TEST_OBJECTS)
	$(CXX) $(CXXSTD) $(CXXFLAGS) $^ -o $@

test: $(TEST_APP)
	$(TEST_APP)

$(BUILD_DIR)/tests/%.o: tests/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXSTD) $(WARNINGS) $(CXXFLAGS) $(CPPFLAGS) -Itests -c $< -o $@

$(BUILD_DIR)/src/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXSTD) $(WARNINGS) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)

-include $(LIB_OBJECTS:.o=.d) $(APP_OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d)
