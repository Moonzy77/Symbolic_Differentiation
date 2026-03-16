CXX := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -Iinclude

ifeq ($(DEBUG),1)
	CXXFLAGS += -g
else
	CXXFLAGS += -O2
endif

BUILD_DIR := build
EXECUTABLE := $(BUILD_DIR)/symbolic_diff
TEST_EXECUTABLE := $(BUILD_DIR)/tests

COMMON_SOURCES := src/symbolic.cpp
APP_SOURCES := $(COMMON_SOURCES) src/main.cpp
TEST_SOURCES := $(COMMON_SOURCES) src/tests.cpp

default: $(EXECUTABLE)

$(EXECUTABLE): $(APP_SOURCES) include/symbolic.hpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(APP_SOURCES) -o $@

$(TEST_EXECUTABLE): $(TEST_SOURCES) include/symbolic.hpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(TEST_SOURCES) -o $@

test: $(TEST_EXECUTABLE)
	@./$(TEST_EXECUTABLE)

eval: $(EXECUTABLE)
	@./$(EXECUTABLE) --eval "$(expression)" $(variables)

diff: $(EXECUTABLE)
	@./$(EXECUTABLE) --diff "$(expression)" --by "$(variable)"

clean:
	rm -rf $(BUILD_DIR)

.PHONY: default test eval diff clean
