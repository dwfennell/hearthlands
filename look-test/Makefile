BUILD_DIR = build
SOURCE_DIR = src

# "make test" runs on the Mac, without the N64 toolchain.
ifneq ($(N64_INST),)
include $(N64_INST)/include/n64.mk
include $(N64_INST)/include/t3d.mk
endif

OBJS = $(BUILD_DIR)/main.o

all: looktest.z64

$(BUILD_DIR)/looktest.elf: $(OBJS)

looktest.z64: N64_ROM_TITLE = "Look Test"

test:
	@mkdir -p $(BUILD_DIR)
	cc -std=gnu17 -Wall -Werror -o $(BUILD_DIR)/test_scene tests/test_scene.c src/scene.c -lm
	$(BUILD_DIR)/test_scene

clean:
	rm -rf $(BUILD_DIR) looktest.z64

-include $(wildcard $(BUILD_DIR)/*.d)

.PHONY: all clean test
