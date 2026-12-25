#pragma once

#include <cstdint>
#include <string>

namespace dosword {

enum class CharAttr : uint8_t {
    None      = 0,
    Bold      = 1 << 0,
    Italic    = 1 << 1,
    Underline = 1 << 2,
    Strike    = 1 << 3,
    SmallCaps = 1 << 4,
};

inline CharAttr operator|(CharAttr a, CharAttr b) {
    return static_cast<CharAttr>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

inline CharAttr operator&(CharAttr a, CharAttr b) {
    return static_cast<CharAttr>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}

inline CharAttr operator~(CharAttr a) {
    return static_cast<CharAttr>(~static_cast<uint8_t>(a));
}

inline CharAttr& operator|=(CharAttr& a, CharAttr b) {
    a = a | b;
    return a;
}

inline CharAttr& operator^=(CharAttr& a, CharAttr b) {
    a = static_cast<CharAttr>(static_cast<uint8_t>(a) ^ static_cast<uint8_t>(b));
    return a;
}

inline bool has_attr(CharAttr mask, CharAttr flag) {
    return (static_cast<uint8_t>(mask) & static_cast<uint8_t>(flag)) != 0;
}

enum class Alignment : uint8_t {
    Left,
    Center,
    Right,
    Justify,
};

struct StyledChar {
    char ch = ' ';
    CharAttr attr = CharAttr::None;
};

struct DocPos {
    std::size_t line = 0;
    std::size_t col = 0;

    bool operator==(const DocPos& o) const { return line == o.line && col == o.col; }
    bool operator!=(const DocPos& o) const { return !(*this == o); }
    bool operator<(const DocPos& o) const {
        return line < o.line || (line == o.line && col < o.col);
    }
    bool operator<=(const DocPos& o) const { return *this < o || *this == o; }
    bool operator>(const DocPos& o) const { return o < *this; }
    bool operator>=(const DocPos& o) const { return o <= *this; }
};

struct Selection {
    DocPos anchor;
    DocPos active;
    bool active_flag = false;

    DocPos start() const { return anchor < active ? anchor : active; }
    DocPos end() const { return anchor < active ? active : anchor; }
    bool empty() const { return !active_flag || anchor == active; }
};

enum class KeyCode : int {
    None = 0,
    Char,
    Enter,
    Backspace,
    Delete,
    Tab,
    Escape,
    Up,
    Down,
    Left,
    Right,
    Home,
    End,
    PageUp,
    PageDown,
    Insert,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    CtrlA, CtrlB, CtrlC, CtrlD, CtrlE, CtrlF, CtrlG, CtrlH,
    CtrlK, CtrlL, CtrlN, CtrlO, CtrlP, CtrlQ, CtrlR, CtrlS,
    CtrlU, CtrlV, CtrlW, CtrlX, CtrlY, CtrlZ,
    AltB, AltC, AltD, AltE, AltF, AltG, AltH, AltI, AltJ,
    AltL, AltO, AltP, AltQ, AltR, AltS, AltT, AltU, AltV,
    AltW, AltX, AltY, AltZ,
    ShiftUp, ShiftDown, ShiftLeft, ShiftRight,
    ShiftHome, ShiftEnd,
};

struct KeyEvent {
    KeyCode code = KeyCode::None;
    char ch = 0;
};

struct ColorPair {
    int fg = 7; // DOS color index 0-15
    int bg = 1; // DOS color index 0-15
};

enum class DosTheme : uint8_t {
    ClassicBlue,
    Monochrome,
    Amber,
};

enum class AppMode : uint8_t {
    Editing,
    Menu,
    Dialog,
    Help,
};

enum class DialogKind : uint8_t {
    None,
    OpenFile,
    SaveAs,
    Search,
    Replace,
    GotoLine,
    About,
    ConfirmQuit,
    PrintPreview,
    WordCount,
    Message,
    Margins,
    SpellCheck,
};

} // namespace dosword
