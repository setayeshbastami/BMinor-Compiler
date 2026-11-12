CXX := $(shell command -v g++ 2>/dev/null || command -v clang++ 2>/dev/null || echo c++)
CXXSTD := -std=c++17
WARNINGS := -Wall -Wextra -Wpedantic -Wshadow -Wconversion
CXXFLAGS ?= -O2
CPPFLAGS += -Isrc -MMD -MP

BUILD_DIR := build
LIB_SOURCES := $(filter-out src/driver/main.cpp,$(wildcard src/*/*.cpp))
APP_SOURCES := src/driver/main.cpp

LIB_OBJECTS := $(LIB_SOURCES:%.cpp=$(BUILD_DIR)/%.o)
APP_OBJECTS := $(APP_SOURCES:%.cpp=$(BUILD_DIR)/%.o)
APP := $(BUILD_DIR)/bminor

.PHONY: all clean

all: $(APP)

$(APP): $(LIB_OBJECTS) $(APP_OBJECTS)
	$(CXX) $(CXXSTD) $(CXXFLAGS) $^ -o $@

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXSTD) $(WARNINGS) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)

-include $(LIB_OBJECTS:.o=.d) $(APP_OBJECTS:.o=.d)
