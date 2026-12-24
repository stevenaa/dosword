#pragma once

#include "dosword/types.hpp"

#include <string>
#include <vector>

namespace dosword {

struct ThemePalette {
    ColorPair text;
    ColorPair bold_text;
    ColorPair border;
    ColorPair title;
    ColorPair ruler;
    ColorPair scrollbar;
    ColorPair selection;
    ColorPair page_break;
    ColorPair diamond;
    ColorPair menu_bar;
    ColorPair menu_hotkey;
    ColorPair menu_active;
    ColorPair status_bar;
    ColorPair message_bar;
    ColorPair dialog_bg;
    ColorPair dialog_border;
    ColorPair dialog_input;
    ColorPair dialog_btn;
    ColorPair dialog_btn_active;
    ColorPair shadow;
};

ThemePalette get_palette(DosTheme theme);

struct Cell {
    std::string glyph = " ";
    ColorPair color;
    bool bold = false;
    bool italic = false;
    bool underline = false;
};

class Screen {
public:
    Screen(int cols = 80, int rows = 25);

    void resize(int cols, int rows);
    int cols() const { return cols_; }
    int rows() const { return rows_; }

    void clear(ColorPair color);
    void put_cell(int x, int y, const std::string& glyph, ColorPair color,
                  bool bold = false, bool italic = false, bool underline = false);
    void put_char(int x, int y, char ch, ColorPair color,
                  bool bold = false, bool italic = false, bool underline = false);
    void put_text(int x, int y, const std::string& text, ColorPair color,
                  bool bold = false, bool italic = false, bool underline = false);
    void fill_rect(int x, int y, int w, int h, const std::string& glyph, ColorPair color);
    void draw_double_box(int x, int y, int w, int h, ColorPair color, ColorPair fill);
    void draw_shadow(int x, int y, int w, int h, ColorPair shadow_color);

    void set_cursor(int x, int y, bool visible);

    std::string render_ansi() const;

private:
    static std::string dos_fg_ansi(int c);
    static std::string dos_bg_ansi(int c);

    int cols_ = 80;
    int rows_ = 25;
    int cursor_x_ = 0;
    int cursor_y_ = 0;
    bool cursor_visible_ = true;
    std::vector<Cell> cells_;
};

} // namespace dosword
