#pragma once

#include "dosword/editor.hpp"
#include "dosword/screen.hpp"
#include "dosword/terminal.hpp"
#include "dosword/types.hpp"

#include <string>
#include <vector>

namespace dosword {

struct MenuItem {
    std::string label;
    char hotkey;
    std::string hint;
};

class App {
public:
    App();

    bool open_initial_file(const std::string& path);
    int run();

    // Exposed for headless rendering/testing.
    void render_frame(Screen& screen) const;
    void handle_key(const KeyEvent& ev);
    Editor& editor() { return editor_; }
    const Editor& editor() const { return editor_; }
    AppMode mode() const { return mode_; }
    bool should_quit() const { return quit_; }

private:
    void handle_editing_key(const KeyEvent& ev);
    void handle_menu_key(const KeyEvent& ev);
    void handle_submenu_key(const KeyEvent& ev);
    void handle_dialog_key(const KeyEvent& ev);
    void handle_help_key(const KeyEvent& ev);

    void execute_menu_item(int index);
    void execute_submenu_item(const std::string& menu, int index);
    void open_submenu(const std::string& name, std::vector<MenuItem> items);

    void open_dialog(DialogKind kind, const std::string& title = "", const std::string& initial1 = "",
                     const std::string& initial2 = "");
    void submit_dialog();
    void close_dialog();

    void draw_document_frame(Screen& screen, const ThemePalette& pal) const;
    void draw_ruler(Screen& screen, const ThemePalette& pal, int inner_x, int y, int inner_w) const;
    void draw_document_body(Screen& screen, const ThemePalette& pal, int inner_x, int start_y,
                            int inner_w, int body_h) const;
    void draw_command_menu(Screen& screen, const ThemePalette& pal) const;
    void draw_status_bar(Screen& screen, const ThemePalette& pal) const;
    void draw_dialog(Screen& screen, const ThemePalette& pal) const;
    void draw_help_overlay(Screen& screen, const ThemePalette& pal) const;

    void cycle_theme();
    std::string format_attr_flags() const;

    Editor editor_;
    Terminal term_;
    Screen screen_;
    DosTheme theme_ = DosTheme::ClassicBlue;
    AppMode mode_ = AppMode::Editing;
    bool quit_ = false;
    bool show_ruler_ = true;

    // Command Menu state
    std::vector<MenuItem> top_menu_;
    int menu_index_ = 0;
    bool in_submenu_ = false;
    std::string submenu_name_;
    std::vector<MenuItem> submenu_items_;
    int submenu_index_ = 0;

    // Dialog state
    DialogKind dialog_kind_ = DialogKind::None;
    std::string dialog_title_;
    std::string dialog_message_;
    std::string dialog_input1_;
    std::string dialog_input2_;
    int dialog_field_ = 0; // 0 = input1, 1 = input2
    bool dialog_case_sensitive_ = false;
    std::string pending_after_save_;
};

} // namespace dosword
