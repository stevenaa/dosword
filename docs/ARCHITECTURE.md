# Architecture

DOSWord is split into clean, decoupled modules with zero external runtime dependencies beyond the POSIX terminal interface:

- `include/dosword/types.hpp` — core enums and value types (`CharAttr`, `Alignment`, `StyledChar`, `DocPos`, `Selection`, `KeyEvent`, `DosTheme`, `AppMode`, `DialogKind`).
- `include/dosword/document.hpp`, `src/document.cpp` — paragraph/character document model, `.dwd` rich serialization, plain `.txt` import/export, search/replace, and document statistics.
- `include/dosword/editor.hpp`, `src/editor.cpp` — cursor navigation, `F8` extend selection, scrap clipboard, undo stack, formatting commands, and word-wrapped `VisualRow` layout.
- `include/dosword/terminal.hpp`, `src/terminal.cpp` — raw-mode POSIX `termios` input/output, `SIGWINCH` resize handling, and ANSI/VT100 escape sequence parsing.
- `include/dosword/screen.hpp`, `src/screen.cpp` — off-screen cell buffer, DOS 16-color palettes, double-line box drawing, drop shadows, and ANSI frame rendering.
- `include/dosword/app.hpp`, `src/app.cpp` — top-level event loop, authentic MS-DOS Word 5.0 `COMMAND:` menu and submenus, modal dialogs, and help overlay.
- `src/main.cpp` — CLI entry point accepting an optional document path.
- `tests/test_dosword.cpp` — unit and headless rendering tests.
