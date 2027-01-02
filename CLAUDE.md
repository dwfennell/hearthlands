# Posterity

A civilization game for the Nintendo 64. `README.md` says how to build and test it, and where things are.

## Keep the manual in step with the game

The manual is `docs/manual/posterity-manual.pdf`. It is made from two things:

- **The words**: `docs/manual/manual.md`. Edit this file, never the PDF. The comment at its top explains the few special marks.
- **The numbers and tables**: read from `game/src/rules/rules.h` each time it is made. In the words, write `{LAST_TURN}`, not `200`.

When a change touches a rule, a unit, a building, a technology, a wonder, a button, a menu or the setup screen:

1. Read the pages of `manual.md` about it, and correct what is no longer true. New numbers fill themselves in, but sentences do not.
2. Run `python3 docs/manual/make_manual.py`. It stops if a page no longer fits or a number has gone. If it asks for a number that `tables.c` does not print, add it there.
3. Look at the pages that changed, and commit the PDF and `built-from.txt` together with the change.

`python3 docs/manual/make_manual.py --check` says whether the PDF is out of date. It notices new numbers and words, but not new behavior: only reading does.

The pictures of the screen come from `docs/demo/shots`. Take new ones when the screen changes. Do not use the painted box art in the manual.

## The shared N64 tools

`n64-tools/` is a copy. Change those tools in `~/src/n64-tools`, run `tests/run.sh` there, then `~/src/n64-tools/give .` from here. `give --check .` says whether the copy is up to date.
