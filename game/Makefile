# "./n64 make -C game" builds game.z64. "AUTOPLAY=1" builds game-auto.z64, a
# self-playing copy for checking in an emulator.
VARIANT = $(if $(AUTOPLAY),-auto$(if $(ISLANDS),-islands)$(if $(CONTINENTS),-continents)$(if $(LARGE),-large)$(if $(PEOPLE),-people)$(if $(TOUR),-tour)$(if $(MOVES),-moves)$(if $(SIGHTS),-sights)$(if $(MENUS),-menus)$(if $(BENCH),-bench)$(if $(REPORT),-report)$(if $(HINTS),-hints))
all: game$(VARIANT).z64

ROM = game$(VARIANT)
BUILD_DIR = build$(VARIANT)
SOURCE_DIR = src
LIBDRAGON_PREVIEW = 2
# Saves 98 KB over level 1 and starts 0.1 s later. Level 3 saves 33 KB more, but takes 0.9 s.
N64_ROM_ELFCOMPRESS = 2

ifneq ($(N64_INST),)
include $(N64_INST)/include/n64.mk
# Text is cut to fit its panel on purpose.
N64_CFLAGS += -Wno-format-truncation

$(BUILD_DIR)/main.o: CFLAGS += $(if $(AUTOPLAY),-DAUTOPLAY $(if $(ISLANDS),-DAUTO_ISLANDS) $(if $(CONTINENTS),-DAUTO_CONTINENTS) $(if $(PEOPLE),-DAUTO_PEOPLE) $(if $(TOUR),-DAUTO_TOUR) $(if $(MOVES),-DAUTO_MOVES) $(if $(LARGE),-DAUTO_LARGE) $(if $(SIGHTS),-DAUTO_SIGHTS) $(if $(MENUS),-DAUTO_MENUS) $(if $(BENCH),-DAUTO_BENCH) $(if $(REPORT),-DAUTO_REPORT) $(if $(HINTS),-DAUTO_HINTS))

# Code that runs for every tile comes first and together. The processor remembers code by its
# address, so pieces 16 KB apart push each other out: that made the map 40% slower once.
HOT = src/view/map_view.c src/n64/drawlist.c
OBJS = $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(HOT) $(filter-out $(HOT),$(wildcard src/*.c src/*/*.c)))
N64_MKDFS_ROOT = $(BUILD_DIR)/fs
SOUNDS = $(patsubst assets/%.wav,$(N64_MKDFS_ROOT)/%.wav64,$(wildcard assets/*.wav))
SPRITES = $(patsubst assets/%.png,$(N64_MKDFS_ROOT)/%.sprite,$(wildcard assets/*.png))

$(BUILD_DIR)/$(ROM).elf: $(OBJS)

$(N64_MKDFS_ROOT)/%.sprite: assets/%.png
	@mkdir -p $(dir $@)
	$(N64_MKSPRITE) --format CI4 -o $(dir $@) $<

# Shades of gray, colored in the game.
$(N64_MKDFS_ROOT)/%.ia4.sprite: assets/%.ia4.png
	@mkdir -p $(dir $@)
	$(N64_MKSPRITE) --format IA4 -o $(dir $@) $<

# Pictures that need more than 16 colors.
$(N64_MKDFS_ROOT)/%.ci8.sprite: assets/%.ci8.png
	@mkdir -p $(dir $@)
	$(N64_MKSPRITE) --format CI8 -o $(dir $@) $<

# The music is most of the sound, so it gets the codec that takes the least room.
$(N64_MKDFS_ROOT)/music.wav64: assets/music.wav
	@mkdir -p $(dir $@)
	$(N64_AUDIOCONV) --wav-compress ulc,quality=80 -o $(dir $@) $<

$(N64_MKDFS_ROOT)/%.wav64: assets/%.wav
	@mkdir -p $(dir $@)
	$(N64_AUDIOCONV) -o $(dir $@) $<

# Everything in that folder goes on the cartridge, so what was made from deleted files has to go.
LEFTOVERS = $(filter-out $(SPRITES) $(SOUNDS),$(wildcard $(N64_MKDFS_ROOT)/*))
$(if $(LEFTOVERS),$(shell rm -f $(LEFTOVERS)))

$(BUILD_DIR)/$(ROM).dfs: $(SPRITES) $(SOUNDS)
$(ROM).z64: $(BUILD_DIR)/$(ROM).dfs
$(ROM).z64: N64_ROM_TITLE = "Posterity"
$(ROM).z64: N64_ROM_SAVETYPE = sram256k

-include $(patsubst %.o,%.d,$(OBJS))
endif

# These run on the Mac, without the N64 toolchain.
# The rules, plus the parts of the view that make no N64 calls.
PURE = $(wildcard src/rules/*.c) $(filter-out %/map_view.c %/hud.c,$(wildcard src/view/*.c))
# Apple's address checker hangs at startup on macOS 26, so the Mac run checks
# array bounds and undefined behavior. "./n64 make -C game memcheck" does the rest.
CHECKS = undefined
HOST = build/host
HOST_FLAGS = -std=gnu17 -O1 -g -Wall -Werror -Wno-misleading-indentation -Wno-unknown-warning-option -Wno-format-truncation -DSELF_CHECK -fsanitize=$(CHECKS) -fno-sanitize-recover=all
TESTS = $(patsubst tests/%.c,$(HOST)/%,$(wildcard tests/test_*.c))

test: $(TESTS)
	@fail=0; for t in $(TESTS); do echo "== $$t"; $$t || fail=1; done; exit $$fail

$(HOST)/%: tests/%.c $(PURE) $(wildcard src/*/*.h) $(wildcard tests/*.h)
	@mkdir -p $(dir $@)
	cc $(HOST_FLAGS) -o $@ $< $(PURE) -lm

# Rivals play each other, for balancing: make league GAMES=200
GAMES = 200
league:
	@mkdir -p $(HOST)
	@/usr/bin/cc -std=gnu17 -O2 -Wall -Werror $(TUNE) -o $(HOST)/league$(NAME) tools/league.c $(wildcard src/rules/*.c)
	@$(HOST)/league$(NAME) $(GAMES)

memcheck:
	$(MAKE) test HOST=build/memcheck CHECKS=address,undefined

clean:
	rm -rf build $(wildcard build-auto*) game.z64 $(wildcard game-auto*.z64)


.PHONY: all test league memcheck clean
