#pragma once

#include "dosword/editor.hpp"
#include "dosword/screen.hpp"
#include "dosword/spellcheck.hpp"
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

    static std::string default_config_path();
    bool load_settings(const std::string& path = "");
    bool save_settings(const std::string& path = "") const;

    // Exposed for headless rendering/testing.
    void render_frame(Screen& screen) const;
    void handle_key(const KeyEvent& ev);
    Editor& editor() { return editor_; }
    const Editor& editor() const { return editor_; }
    AppMode mode() const { return mode_; }
    DosTheme theme() const { return theme_; }
    bool show_ruler() const { return show_ruler_; }
    bool default_double_spaced() const { return default_double_spaced_; }
    int default_left_margin() const { return default_left_margin_; }
    int default_right_margin() const { return default_right_margin_; }
    bool should_quit() const { return quit_; }
    SpellChecker& spell_checker() { return spell_; }
    const SpellChecker& spell_checker() const { return spell_; }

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
    void toggle_ruler();
    void toggle_double_spacing();
    void reset_document_with_defaults();
    void start_spell_check();
    void advance_spell_check(DocPos from);
    void persist_settings_if_enabled() const;
    std::string format_attr_flags() const;

    Editor editor_;
    SpellChecker spell_;
    Terminal term_;
    Screen screen_;
    DosTheme theme_ = DosTheme::ClassicBlue;
    AppMode mode_ = AppMode::Editing;
    bool quit_ = false;
    bool show_ruler_ = true;
    bool default_double_spaced_ = false;
    int default_left_margin_ = 0;
    int default_right_margin_ = 70;
    std::string settings_path_;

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

    // Spell check state
    SpellIssue spell_issue_;
    std::vector<std::string> spell_suggestions_;
    bool has_spell_issue_ = false;
};

} // namespace dosword
