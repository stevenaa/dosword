#include "dosword/screen.hpp"

#include <sstream>

namespace dosword {

ThemePalette get_palette(DosTheme theme) {
    switch (theme) {
        case DosTheme::Monochrome:
            return ThemePalette{
                .text              = {7, 0},
                .bold_text         = {15, 0},
                .border            = {7, 0},
                .title             = {0, 7},
                .ruler             = {8, 0},
                .scrollbar         = {7, 0},
                .selection         = {0, 7},
                .page_break        = {8, 0},
                .diamond           = {15, 0},
                .menu_bar          = {7, 0},
                .menu_hotkey       = {15, 0},
                .menu_active       = {0, 7},
                .status_bar        = {0, 7},
                .message_bar       = {7, 0},
                .dialog_bg         = {7, 0},
                .dialog_border     = {15, 0},
                .dialog_input      = {0, 7},
                .dialog_btn        = {7, 0},
                .dialog_btn_active = {0, 15},
                .shadow            = {8, 0},
            };
        case DosTheme::Amber:
            return ThemePalette{
                .text              = {3, 0},
                .bold_text         = {11, 0},
                .border            = {3, 0},
                .title             = {0, 3},
                .ruler             = {3, 0},
                .scrollbar         = {3, 0},
                .selection         = {0, 11},
                .page_break        = {3, 0},
                .diamond           = {11, 0},
                .menu_bar          = {3, 0},
                .menu_hotkey       = {11, 0},
                .menu_active       = {0, 11},
                .status_bar        = {0, 3},
                .message_bar       = {11, 0},
                .dialog_bg         = {11, 0},
                .dialog_border     = {11, 0},
                .dialog_input      = {0, 3},
                .dialog_btn        = {3, 0},
                .dialog_btn_active = {0, 11},
                .shadow            = {8, 0},
            };
        case DosTheme::ClassicBlue:
        default:
            return ThemePalette{
                .text              = {15, 4}, // bright white on blue
                .bold_text         = {14, 4}, // yellow on blue
                .border            = {11, 4}, // bright cyan on blue
                .title             = {4, 15}, // blue on bright white
                .ruler             = {11, 4}, // bright cyan on blue
                .scrollbar         = {11, 4}, // bright cyan on blue
                .selection         = {0, 7},  // black on light gray
                .page_break        = {11, 4},
                .diamond           = {14, 4}, // yellow diamond
                .menu_bar          = {7, 0},  // gray on black
                .menu_hotkey       = {15, 0}, // bright white on black
                .menu_active       = {0, 6},  // black on cyan
                .status_bar        = {0, 6},  // black on cyan
                .message_bar       = {14, 0}, // yellow on black
                .dialog_bg         = {0, 7},  // black on gray
                .dialog_border     = {15, 7}, // bright white on gray
                .dialog_input      = {15, 4}, // white on blue
                .dialog_btn        = {0, 7},
                .dialog_btn_active = {15, 4},
                .shadow            = {8, 0},
            };
    }
}

// Map DOS/CGA color indices (0..15) using standard IRGB bit layout:
// 0=Black, 1=Red, 2=Green, 3=Yellow, 4=Blue, 5=Magenta, 6=Cyan, 7=White
// Wait: we use ANSI color index 0..7 directly for convenience, +8 for bright!
std::string Screen::dos_fg_ansi(int c) {
    if (c >= 0 && c <= 7) return std::to_string(30 + c);
    if (c >= 8 && c <= 15) return std::to_string(90 + (c - 8));
    return "37";
}

std::string Screen::dos_bg_ansi(int c) {
    if (c >= 0 && c <= 7) return std::to_string(40 + c);
    if (c >= 8 && c <= 15) return std::to_string(100 + (c - 8));
    return "44";
}

Screen::Screen(int cols, int rows) {
    resize(cols, rows);
}

void Screen::resize(int cols, int rows) {
    cols_ = cols > 0 ? cols : 80;
    rows_ = rows > 0 ? rows : 25;
    cells_.assign(static_cast<std::size_t>(cols_ * rows_), Cell{});
}

void Screen::clear(ColorPair color) {
    for (auto& c : cells_) {
        c.glyph = " ";
        c.color = color;
        c.bold = false;
        c.italic = false;
        c.underline = false;
    }
}

void Screen::put_cell(int x, int y, const std::string& glyph, ColorPair color,
                      bool bold, bool italic, bool underline) {
    if (x < 0 || x >= cols_ || y < 0 || y >= rows_) return;
    Cell& cell = cells_[static_cast<std::size_t>(y * cols_ + x)];
    cell.glyph = glyph;
    cell.color = color;
    cell.bold = bold;
    cell.italic = italic;
    cell.underline = underline;
}

void Screen::put_char(int x, int y, char ch, ColorPair color,
                      bool bold, bool italic, bool underline) {
    put_cell(x, y, std::string(1, ch), color, bold, italic, underline);
}

void Screen::put_text(int x, int y, const std::string& text, ColorPair color,
                      bool bold, bool italic, bool underline) {
    int cx = x;
    std::size_t i = 0;
    while (i < text.size() && cx < cols_) {
        unsigned char lead = static_cast<unsigned char>(text[i]);
        std::size_t len = 1;
        if ((lead & 0xE0) == 0xC0) len = 2;
        else if ((lead & 0xF0) == 0xE0) len = 3;
        else if ((lead & 0xF8) == 0xF0) len = 4;
        if (i + len > text.size()) len = text.size() - i;
        put_cell(cx, y, text.substr(i, len), color, bold, italic, underline);
        cx++;
        i += len;
    }
}

void Screen::fill_rect(int x, int y, int w, int h, const std::string& glyph, ColorPair color) {
    for (int row = y; row < y + h; ++row) {
        for (int col = x; col < x + w; ++col) {
            put_cell(col, row, glyph, color);
        }
    }
}

void Screen::draw_double_box(int x, int y, int w, int h, ColorPair color, ColorPair fill) {
    if (w < 2 || h < 2) return;
    fill_rect(x + 1, y + 1, w - 2, h - 2, " ", fill);
    put_cell(x, y, "\u2554", color);             // ╔
    put_cell(x + w - 1, y, "\u2557", color);     // ╗
    put_cell(x, y + h - 1, "\u255A", color);     // ╚
    put_cell(x + w - 1, y + h - 1, "\u255D", color); // ╝
    for (int col = x + 1; col < x + w - 1; ++col) {
        put_cell(col, y, "\u2550", color);         // ═
        put_cell(col, y + h - 1, "\u2550", color); // ═
    }
    for (int row = y + 1; row < y + h - 1; ++row) {
        put_cell(x, row, "\u2551", color);         // ║
        put_cell(x + w - 1, row, "\u2551", color); // ║
    }
}

void Screen::draw_shadow(int x, int y, int w, int h, ColorPair shadow_color) {
    for (int row = y + 1; row <= y + h; ++row) {
        put_cell(x + w, row, "\u2591", shadow_color); // ░
    }
    for (int col = x + 1; col <= x + w; ++col) {
        put_cell(col, y + h, "\u2591", shadow_color); // ░
    }
}

void Screen::set_cursor(int x, int y, bool visible) {
    cursor_x_ = x;
    cursor_y_ = y;
    cursor_visible_ = visible;
}

std::string Screen::render_ansi() const {
    std::string out;
    out.reserve(static_cast<std::size_t>(cols_ * rows_ * 6));
    out += "\x1b[?25l\x1b[H";

    int last_fg = -1;
    int last_bg = -1;
    bool last_bold = false;
    bool last_italic = false;
    bool last_underline = false;

    for (int y = 0; y < rows_; ++y) {
        if (y > 0) out += "\r\n";
        for (int x = 0; x < cols_; ++x) {
            const Cell& cell = cells_[static_cast<std::size_t>(y * cols_ + x)];
            if (cell.color.fg != last_fg || cell.color.bg != last_bg ||
                cell.bold != last_bold || cell.italic != last_italic ||
                cell.underline != last_underline) {
                out += "\x1b[0;";
                out += dos_fg_ansi(cell.color.fg);
                out.push_back(';');
                out += dos_bg_ansi(cell.color.bg);
                if (cell.bold) out += ";1";
                if (cell.italic) out += ";3";
                if (cell.underline) out += ";4";
                out.push_back('m');
                last_fg = cell.color.fg;
                last_bg = cell.color.bg;
                last_bold = cell.bold;
                last_italic = cell.italic;
                last_underline = cell.underline;
            }
            out += cell.glyph;
        }
    }
    out += "\x1b[0m";
    if (cursor_visible_) {
        out += "\x1b[" + std::to_string(cursor_y_ + 1) + ";" + std::to_string(cursor_x_ + 1) + "H\x1b[?25h";
    }
    return out;
}

} // namespace dosword
