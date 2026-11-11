# Build: make        Test: make test        Clean: make clean
# On Windows (MinGW) use:  mingw32-make   (or just run build.bat)

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pthread -Iinclude
BUILD    := build

ifeq ($(OS),Windows_NT)
  EXE    := .exe
  PYTHON ?= python
else
  EXE    :=
  PYTHON ?= python3
endif

HEADERS := $(wildcard include/pandemic/*.hpp)
PROGRAMS := $(BUILD)/pandemic$(EXE) $(BUILD)/sweep$(EXE)
TESTBIN  := $(BUILD)/test_units$(EXE)

all: $(PROGRAMS)

$(BUILD):
	mkdir $(BUILD)

$(BUILD)/pandemic$(EXE): src/main.cpp $(HEADERS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $< -o $@

$(BUILD)/sweep$(EXE): src/sweep.cpp $(HEADERS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $< -o $@

$(TESTBIN): tests/test_units.cpp $(HEADERS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $< -o $@

test: all $(TESTBIN)
	$(TESTBIN)
	$(PYTHON) tests/run_tests.py

clean:
	-rm -rf $(BUILD) tests/tmp

.PHONY: all test clean
