# "make test" and "make simulate" run on the Mac, without the N64 toolchain.
RULES = $(wildcard src/rules/*.c)
# Apple's address checker hangs at startup on macOS 26, so the Mac run checks
# array bounds and undefined behavior. "./n64 make -C game memcheck" does the rest.
CHECKS = undefined
HOST = build/host
HOST_FLAGS = -std=gnu17 -O1 -g -Wall -Werror -fsanitize=$(CHECKS) -fno-sanitize-recover=all
TESTS = $(patsubst tests/%.c,$(HOST)/%,$(wildcard tests/test_*.c))

test: $(TESTS)
	@fail=0; for t in $(TESTS); do echo "== $$t"; $$t || fail=1; done; exit $$fail

$(HOST)/%: tests/%.c $(RULES) $(wildcard src/*/*.h) tests/check.h
	@mkdir -p $(dir $@)
	cc $(HOST_FLAGS) -o $@ $< $(RULES) -lm

memcheck:
	$(MAKE) test HOST=build/memcheck CHECKS=address,undefined

clean:
	rm -rf build

.PHONY: test memcheck clean
