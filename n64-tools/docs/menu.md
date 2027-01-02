# How the menu finds a game's pictures

From reading the source of [SummerStation64](https://github.com/Kerillian0/SummerStation64) v0.7b, a version of
N64FlashcartMenu, on 2027-01-01. Other versions may differ.

- **Where:** homebrew goes by the title in the ROM's header, not by its file name:
  `/menu/metadata/homebrew/<title>/`. A game counts as homebrew when the middle of its code is `ED`, as in `NEDE`, or
  when it has no proper code. The title has at most 20 letters.
- **Names and sizes**, all PNG, in lower case:

  | File | Size |
  |---|---|
  | `boxart_front.png`, `boxart_back.png` | 158x112 |
  | `boxart_top.png`, `boxart_bottom.png` | 158x22 |
  | `boxart_left.png`, `boxart_right.png` | 112x22 |
  | `gamepak_front.png`, `gamepak_back.png` | 158x112, the whole cartridge with its sticker |

- **The cartridge when a game starts** comes from `gamepak_front.png`, but not in every version:
  - v0.6 only shows the cartridges in its own pack (`/menu/art.pak`). Homebrew gets a plain one.
  - v0.7b puts the front of the box and the file's name on a plain one. It does look for `gamepak_front.png`, but
    without the title, so it never finds homebrew's.
  - [Pull request 17](https://github.com/Kerillian0/SummerStation64/pull/17) makes it find them.
- `logo.sprite` in the same folder is the title picture on the game's page. It is not needed for the rest.
- The menu is `/sc64menu.n64` on the card. Replacing it is not a firmware update.
