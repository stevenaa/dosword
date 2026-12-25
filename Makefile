CXX := g++
CXXFLAGS_COMMON := -std=c++20 -Wall -Wextra -Wpedantic -MMD -MP -Iinclude
CXXFLAGS_RELEASE := $(CXXFLAGS_COMMON) -O2 -DNDEBUG
CXXFLAGS_DEBUG := $(CXXFLAGS_COMMON) -g -O0 -DDEBUG

BUILD_DIR := build
OBJ_RELEASE_DIR := $(BUILD_DIR)/obj/release
OBJ_DEBUG_DIR := $(BUILD_DIR)/obj/debug
BIN_DIR := $(BUILD_DIR)/bin
LIB_DIR := $(BUILD_DIR)/lib
DIST_DIR := $(BUILD_DIR)/dist

CORE_SRCS := \
	src/document.cpp \
	src/editor.cpp \
	src/spellcheck.cpp \
	src/terminal.cpp \
	src/screen.cpp \
	src/app.cpp

MAIN_SRC := src/main.cpp
TEST_SRCS := $(wildcard tests/test_*.cpp)

CORE_OBJS_RELEASE := $(patsubst src/%.cpp,$(OBJ_RELEASE_DIR)/%.o,$(CORE_SRCS))
MAIN_OBJ_RELEASE := $(OBJ_RELEASE_DIR)/main.o

CORE_OBJS_DEBUG := $(patsubst src/%.cpp,$(OBJ_DEBUG_DIR)/%.o,$(CORE_SRCS))
MAIN_OBJ_DEBUG := $(OBJ_DEBUG_DIR)/main.o

TEST_BINS := $(patsubst tests/%.cpp,$(BIN_DIR)/%,$(TEST_SRCS))

TARGET_RELEASE := $(BIN_DIR)/dosword
TARGET_DEBUG := $(BIN_DIR)/dosword-debug

PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin
INSTALL ?= install

DEPS := $(patsubst %.o,%.d,$(CORE_OBJS_RELEASE) $(MAIN_OBJ_RELEASE) $(CORE_OBJS_DEBUG) $(MAIN_OBJ_DEBUG))

.PHONY: all build debug test install uninstall clean dirs

all: build

build: $(TARGET_RELEASE)

debug: $(TARGET_DEBUG)

dirs:
	@mkdir -p $(OBJ_RELEASE_DIR) $(OBJ_DEBUG_DIR) $(BIN_DIR) $(LIB_DIR) $(DIST_DIR)

$(TARGET_RELEASE): $(CORE_OBJS_RELEASE) $(MAIN_OBJ_RELEASE) | dirs
	$(CXX) $(CXXFLAGS_RELEASE) -o $@ $^

$(OBJ_RELEASE_DIR)/%.o: src/%.cpp | dirs
	$(CXX) $(CXXFLAGS_RELEASE) -c -o $@ $<

$(TARGET_DEBUG): $(CORE_OBJS_DEBUG) $(MAIN_OBJ_DEBUG) | dirs
	$(CXX) $(CXXFLAGS_DEBUG) -o $@ $^

$(OBJ_DEBUG_DIR)/%.o: src/%.cpp | dirs
	$(CXX) $(CXXFLAGS_DEBUG) -c -o $@ $<

$(BIN_DIR)/test_%: tests/test_%.cpp $(CORE_OBJS_DEBUG) | dirs
	$(CXX) $(CXXFLAGS_DEBUG) -o $@ $< $(CORE_OBJS_DEBUG)

test: $(TEST_BINS)
	@for t in $(TEST_BINS); do \
		echo "Running $$t..."; \
		./$$t || exit 1; \
	done

install: $(TARGET_RELEASE)
	$(INSTALL) -d $(DESTDIR)$(BINDIR)
	$(INSTALL) -m 0755 $(TARGET_RELEASE) $(DESTDIR)$(BINDIR)/dosword

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/dosword

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
