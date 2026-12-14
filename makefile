BUILD_DIR ?= build-user

.PHONY: install linux test clean

install: linux
	@install -m 755 $(BUILD_DIR)/objscript /usr/local/bin/objscript

linux:
	@mkdir -p $(BUILD_DIR)
	@gcc -std=c23 -o $(BUILD_DIR)/objscript src/obj.c

test: linux
	@sh tests/run.sh $(BUILD_DIR)/objscript

clean:
	@rm -rf $(BUILD_DIR)