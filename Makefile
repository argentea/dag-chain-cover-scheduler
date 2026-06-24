CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pedantic
CPPFLAGS ?= -Iinclude
PYTHON ?= python3

BUILD_DIR := build
OUT_DIR := out
APP := $(BUILD_DIR)/min_chain_cover
TEST_APP := $(BUILD_DIR)/chain_cover_tests
LIB_SOURCES := src/dag.cpp src/chain_cover.cpp
APP_OBJECTS := $(LIB_SOURCES:src/%.cpp=$(BUILD_DIR)/%.o) $(BUILD_DIR)/main.o
TEST_OBJECTS := $(LIB_SOURCES:src/%.cpp=$(BUILD_DIR)/%.o) $(BUILD_DIR)/chain_cover_tests.o

.PHONY: all test demo clean

all: $(APP) $(TEST_APP)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(OUT_DIR):
	mkdir -p $(OUT_DIR)

$(BUILD_DIR)/%.o: src/%.cpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/chain_cover_tests.o: tests/chain_cover_tests.cpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(APP): $(APP_OBJECTS)
	$(CXX) $(CXXFLAGS) $(APP_OBJECTS) -o $@

$(TEST_APP): $(TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) $(TEST_OBJECTS) -o $@

test: $(TEST_APP)
	$(TEST_APP)

demo: $(APP) | $(OUT_DIR)
	$(APP) --input examples/compiler_schedule.txt --output $(OUT_DIR)/compiler_schedule.json --target-chains 8
	$(PYTHON) scripts/render_html.py --input $(OUT_DIR)/compiler_schedule.json --output $(OUT_DIR)/compiler_schedule.html
	$(APP) --input examples/greedy_counterexample.txt --output $(OUT_DIR)/greedy_counterexample.json --target-chains 8
	$(PYTHON) scripts/render_html.py --input $(OUT_DIR)/greedy_counterexample.json --output $(OUT_DIR)/greedy_counterexample.html
	$(APP) --input examples/layered.txt --output $(OUT_DIR)/layered.json --target-chains 8
	$(PYTHON) scripts/render_html.py --input $(OUT_DIR)/layered.json --output $(OUT_DIR)/layered.html

clean:
	rm -rf $(BUILD_DIR) $(OUT_DIR)
