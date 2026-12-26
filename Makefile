BUILD_DIR ?= build
.PHONY: build test
build:
	cmake -S . -B "$(BUILD_DIR)"
	cmake --build "$(BUILD_DIR)" --parallel
test: build
	ctest --test-dir "$(BUILD_DIR)" --output-on-failure
	PYTHONPATH=python SGF_TREE_LIBRARY="$(abspath $(BUILD_DIR))/libsgf.so" python3 -m unittest discover -s python/tests
	node --test web/*.test.cjs
