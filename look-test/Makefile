# "make AUTOPLAY=1" builds a self-playing copy for checking in an emulator.
ROM = looktest$(if $(AUTOPLAY),-auto)
BUILD_DIR = build$(if $(AUTOPLAY),-auto)
SOURCE_DIR = src

# "make test" runs on the Mac, without the N64 toolchain.
ifneq ($(N64_INST),)
include $(N64_INST)/include/n64.mk
include $(N64_INST)/include/t3d.mk
endif

all: $(ROM).z64

$(BUILD_DIR)/main.o: CFLAGS += $(if $(AUTOPLAY),-DAUTOPLAY)

OBJS = $(BUILD_DIR)/main.o $(BUILD_DIR)/timing.o $(BUILD_DIR)/scene.o $(BUILD_DIR)/view_sprites.o $(BUILD_DIR)/view_3d.o

N64_MKDFS_ROOT = $(BUILD_DIR)/fs
SPRITES = $(patsubst assets/%.png,$(N64_MKDFS_ROOT)/%.sprite,$(wildcard assets/*.png))

$(BUILD_DIR)/$(ROM).elf: $(OBJS)

$(N64_MKDFS_ROOT)/%.sprite: assets/%.png
	@mkdir -p $(dir $@)
	$(N64_MKSPRITE) --format CI4 -o $(dir $@) $<

$(BUILD_DIR)/$(ROM).dfs: $(SPRITES)

$(ROM).z64: $(BUILD_DIR)/$(ROM).dfs
$(ROM).z64: N64_ROM_TITLE = "Look Test"

test:
	@mkdir -p $(BUILD_DIR)
	cc -std=gnu17 -Wall -Werror -o $(BUILD_DIR)/test_scene tests/test_scene.c src/scene.c -lm
	cc -std=gnu17 -Wall -Werror -o $(BUILD_DIR)/test_timing tests/test_timing.c src/timing.c -lm
	$(BUILD_DIR)/test_scene
	$(BUILD_DIR)/test_timing

clean:
	rm -rf build build-auto looktest.z64 looktest-auto.z64

-include $(wildcard $(BUILD_DIR)/*.d)

.PHONY: all clean test
