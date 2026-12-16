CXX      ?= g++
STD      := -std=c++23
WARNINGS := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion

RELEASE_FLAGS := -O2 -DNDEBUG
DEBUG_FLAGS   := -O0 -g3 -fno-omit-frame-pointer \
                 -fsanitize=address,undefined -fno-sanitize-recover=all

SRCS := $(wildcard src/*.cpp)
HDRS := $(wildcard src/*.hpp)

BUILD      ?= debug
HIDDEN_DIR ?= $(HOME)/src/order-book-hidden-tests
TIMEOUT    ?= 5

.PHONY: release debug test hidden clean

release: build/release/order_book
debug: build/debug/order_book

build/release/order_book: $(SRCS) $(HDRS)
	@mkdir -p $(@D)
	$(CXX) $(STD) $(WARNINGS) $(RELEASE_FLAGS) $(SRCS) -o $@

build/debug/order_book: $(SRCS) $(HDRS)
	@mkdir -p $(@D)
	$(CXX) $(STD) $(WARNINGS) $(DEBUG_FLAGS) $(SRCS) -o $@

test: build/$(BUILD)/order_book
	@tests/run_tests.sh $< tests/visible $(TIMEOUT)

hidden: build/$(BUILD)/order_book
	@tests/run_tests.sh $< $(HIDDEN_DIR) $(TIMEOUT) --quiet

clean:
	rm -rf build
