# Portable build entry point, matching the top-level layout of Scrapheart.
BUILD_DIR ?= build
BUILD_TYPE := Debug
ifdef RELEASE
BUILD_TYPE := Release
endif
.PHONY: all test verify clean
all:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)
	cmake --build $(BUILD_DIR)
test: all
	ctest --test-dir $(BUILD_DIR) --output-on-failure
verify: all
	./firstdawn --verify
clean:
	cmake --build $(BUILD_DIR) --target clean
