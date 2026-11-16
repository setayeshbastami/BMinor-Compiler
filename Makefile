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

SANITIZE_DIR := build-sanitize
SANITIZE_FLAGS := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all

.PHONY: all tests test golden golden-update check sanitize clean

all: $(APP)

$(APP): $(LIB_OBJECTS) $(APP_OBJECTS)
	$(CXX) $(CXXSTD) $(CXXFLAGS) $^ -o $@

tests: $(TEST_APP)

$(TEST_APP): $(LIB_OBJECTS) $(TEST_OBJECTS)
	$(CXX) $(CXXSTD) $(CXXFLAGS) $^ -o $@

test: $(TEST_APP)
	$(TEST_APP)

golden: $(APP)
	BMINOR=$(APP) bash tests/golden.sh check

golden-update: $(APP)
	BMINOR=$(APP) bash tests/golden.sh update

check: test golden

sanitize:
	$(MAKE) BUILD_DIR=$(SANITIZE_DIR) CXXFLAGS="$(SANITIZE_FLAGS)" $(SANITIZE_DIR)/bminor $(SANITIZE_DIR)/bminor_tests
	$(SANITIZE_DIR)/bminor_tests
	BMINOR=$(SANITIZE_DIR)/bminor bash tests/golden.sh check

$(BUILD_DIR)/tests/%.o: tests/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXSTD) $(WARNINGS) $(CXXFLAGS) $(CPPFLAGS) -Itests -c $< -o $@

$(BUILD_DIR)/src/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXSTD) $(WARNINGS) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR) $(SANITIZE_DIR)

-include $(LIB_OBJECTS:.o=.d) $(APP_OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d)
