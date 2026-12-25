# DOSWord — MS-DOS Word 5.0 Clone

A zero-dependency C++20 terminal word processor modeled after **Microsoft Word for MS-DOS 5.0**.

## Features

- **Classic DOS Word 5.0 UI**: double-line CP437 box-drawing frame, document title bar, ruler bar (`[`, `]`, tab stops `T`), vertical scrollbar, end-of-document diamond (`♦`), page break markers, and bottom `COMMAND:` menu + status line.
- **Three CRT Themes** (`F10`): Classic Blue, Monochrome (MDA/Hercules), and Amber CRT.
- **Rich Document Model**: per-character **Bold**, *Italic*, Underline, Strikethrough, and per-paragraph alignment (Left, Center, Right, Justify), double line spacing (`Alt+D`), and manual page breaks.
- **File Formats**:
  - `.dwd` — DOSWord markup preserving formatting, alignment, double spacing, margins, and page breaks.
  - `.txt` — plain text import/export.
- **Editing Essentials**: word wrap within margins, `F8` EXTEND selection (and `Shift+Arrows`), Scrap clipboard (Copy / Cut / Paste), Insert/Overtype mode, multi-level Undo, Search & Replace, Jump to Line, Margins dialog, Print Preview, live status-bar word count (`W <count>`) + `F7` statistics, and interactive spell check (`F11` / `Options -> Check`).
- **Persistent Settings**: saves theme, ruler visibility, search case sensitivity, default double spacing, and default margins to `$XDG_CONFIG_HOME/dosword/settings.conf` (fallback: `~/.config/dosword/settings.conf`), and custom spell-check words to `user_dict.txt` in the same directory.

## Requirements

- C++20 compiler (`g++`) and `make`
- POSIX terminal (Linux / macOS / BSD)
- Optional: system word list (`/usr/share/dict/words`, e.g. `words` on Fedora/Arch or `wamerican` on Debian/Ubuntu) for spell check

## Build & Run

Following [repo-layout.txt](repo-layout.txt):

```sh
make           # build release binary -> build/bin/dosword
make debug     # build debug binary   -> build/bin/dosword-debug
make test      # build & run tests    -> build/bin/test_dosword
make install   # install to $(PREFIX)/bin (default: ~/.local/bin)
make uninstall # remove installed binary
make clean     # remove build/
```

Run with the included sample document:

```sh
./build/bin/dosword assets/sample.dwd
```

## Install

```sh
make install                        # installs to ~/.local/bin/dosword
sudo make install PREFIX=/usr/local # installs to /usr/local/bin/dosword
make uninstall                      # removes installed binary
```

`DESTDIR`, `PREFIX`, `BINDIR`, and `INSTALL` can all be overridden (for example, `make install DESTDIR=/tmp/pkg PREFIX=/usr`).

Once installed:

```sh
dosword [file.dwd|file.txt]
dosword --help
```

## Keybindings

| Key | Action |
|-----|--------|
| `ESC` | Open / close `COMMAND:` menu |
| `F1` | Help overlay |
| `F2` / `Ctrl+S` | Save |
| `F3` / `F4` / `Ctrl+F` | Find Next / Search |
| `Ctrl+H` | Search & Replace |
| `F5` / `Ctrl+O` | Load file |
| `F6` / `Ctrl+G` | Jump to line |
| `F7` | Document statistics |
| `F8` | Toggle EXTEND selection mode |
| `F9` | Toggle ruler bar |
| `F10` | Cycle CRT theme |
| `F11` | Interactive spell check (`1-5` fix, `I` ignore, `A` add, `N` next) |
| `Alt+B` / `Ctrl+B` | Toggle Bold |
| `Alt+I` | Toggle Italic |
| `Alt+U` / `Ctrl+U` | Toggle Underline |
| `Alt+S` | Toggle Strikethrough |
| `Alt+D` | Toggle double line spacing |
| `Alt+L` / `C` / `R` / `J` | Align Left / Center / Right / Justify |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copy / Cut / Paste via Scrap |
| `Ctrl+Y` | Delete line to Scrap |
| `Ctrl+Z` | Undo |
| `Ctrl+Q` / `Alt+X` | Quit |

## Documentation & Layout

- `include/dosword/` — public headers
- `src/` — implementation and entry point
- `tests/` — unit and headless rendering tests
- `assets/sample.dwd` — sample document
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — module breakdown

## License

MIT — see [LICENSE](LICENSE).
