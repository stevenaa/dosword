#include "dosword/app.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

namespace dosword {

App::App() {
    top_menu_ = {
        {"Alpha",    'A', "Return to document editing."},
        {"Copy",     'C', "Copy selected text to scrap."},
        {"Delete",   'D', "Delete selected text to scrap."},
        {"Format",   'F', "Character style, paragraph alignment, and margins."},
        {"Help",     'H', "Display keyboard shortcuts and command reference."},
        {"Insert",   'I', "Insert text from scrap or page break."},
        {"Jump",     'J', "Jump to a specific line number."},
        {"Options",  'O', "Toggle ruler bar and switch CRT color theme."},
        {"Print",    'P', "Preview paginated print output."},
        {"Quit",     'Q', "Exit DOSWord."},
        {"Replace",  'R', "Search and replace text throughout the document."},
        {"Search",   'S', "Search forward for text."},
        {"Transfer", 'T', "Clear, Load, Save, or Save As document."},
        {"Undo",     'U', "Undo the last editing operation."},
    };
}

bool App::open_initial_file(const std::string& path) {
    std::string err;
    if (editor_.document().load_from_file(path, err)) {
        editor_.set_status_message("Loaded " + path);
        return true;
    }
    editor_.set_status_message(err);
    return false;
}

int App::run() {
    if (!term_.init()) {
        std::fprintf(stderr, "dosword: interactive terminal (TTY) required.\n");
        return 1;
    }
    screen_.resize(term_.cols(), term_.rows());

    while (!quit_) {
        screen_.resize(term_.cols(), term_.rows());
        render_frame(screen_);
        term_.write_raw(screen_.render_ansi());
        term_.flush();

        KeyEvent ev = term_.read_key();
        if (ev.code == KeyCode::None) continue;
        handle_key(ev);
    }

    term_.shutdown();
    return 0;
}

void App::handle_key(const KeyEvent& ev) {
    switch (mode_) {
        case AppMode::Editing:
            handle_editing_key(ev);
            break;
        case AppMode::Menu:
            if (in_submenu_) handle_submenu_key(ev);
            else handle_menu_key(ev);
            break;
        case AppMode::Dialog:
            handle_dialog_key(ev);
            break;
        case AppMode::Help:
            handle_help_key(ev);
            break;
    }
}

void App::handle_editing_key(const KeyEvent& ev) {
    int body_h = std::max(4, screen_.rows() - 5 - (show_ruler_ ? 1 : 0));

    switch (ev.code) {
        case KeyCode::Escape:
            mode_ = AppMode::Menu;
            in_submenu_ = false;
            return;
        case KeyCode::F1:
            mode_ = AppMode::Help;
            return;
        case KeyCode::F2:
        case KeyCode::CtrlS: {
            if (editor_.document().filepath().empty()) {
                open_dialog(DialogKind::SaveAs, "TRANSFER SAVE AS");
            } else {
                std::string err;
                if (editor_.document().save_to_file(editor_.document().filepath(), err)) {
                    editor_.document().set_dirty(false);
                    editor_.set_status_message("Saved " + editor_.document().filepath());
                } else {
                    editor_.set_status_message(err);
                }
            }
            return;
        }
        case KeyCode::F3:
            editor_.find_next();
            return;
        case KeyCode::F4:
            open_dialog(DialogKind::Search, "SEARCH", editor_.last_search());
            return;
        case KeyCode::F5:
        case KeyCode::CtrlO:
            open_dialog(DialogKind::OpenFile, "TRANSFER LOAD");
            return;
        case KeyCode::F6:
        case KeyCode::CtrlG:
            open_dialog(DialogKind::GotoLine, "JUMP TO LINE",
                        std::to_string(editor_.cursor().line + 1));
            return;
        case KeyCode::F7:
            open_dialog(DialogKind::WordCount, "DOCUMENT STATISTICS");
            return;
        case KeyCode::F8:
            editor_.toggle_extend_mode();
            return;
        case KeyCode::F9:
            show_ruler_ = !show_ruler_;
            editor_.set_status_message(show_ruler_ ? "Ruler ON." : "Ruler OFF.");
            return;
        case KeyCode::F10:
            cycle_theme();
            return;
        case KeyCode::CtrlQ:
        case KeyCode::AltX:
            if (editor_.document().dirty()) {
                open_dialog(DialogKind::ConfirmQuit, "QUIT DOSWORD");
            } else {
                quit_ = true;
            }
            return;
        case KeyCode::CtrlN:
            editor_.reset_document();
            return;
        case KeyCode::CtrlA:
            editor_.select_all();
            return;
        case KeyCode::CtrlB:
        case KeyCode::AltB:
            editor_.toggle_attr(CharAttr::Bold);
            return;
        case KeyCode::AltI:
            editor_.toggle_attr(CharAttr::Italic);
            return;
        case KeyCode::CtrlU:
        case KeyCode::AltU:
            editor_.toggle_attr(CharAttr::Underline);
            return;
        case KeyCode::AltS:
            editor_.toggle_attr(CharAttr::Strike);
            return;
        case KeyCode::AltL:
            editor_.set_alignment(Alignment::Left);
            editor_.set_status_message("Paragraph aligned Left.");
            return;
        case KeyCode::AltC:
            editor_.set_alignment(Alignment::Center);
            editor_.set_status_message("Paragraph aligned Center.");
            return;
        case KeyCode::AltR:
            editor_.set_alignment(Alignment::Right);
            editor_.set_status_message("Paragraph aligned Right.");
            return;
        case KeyCode::AltJ:
            editor_.set_alignment(Alignment::Justify);
            editor_.set_status_message("Paragraph Justified.");
            return;
        case KeyCode::CtrlC:
            editor_.copy_to_scrap();
            return;
        case KeyCode::CtrlX:
            editor_.cut_to_scrap();
            return;
        case KeyCode::CtrlV:
            editor_.paste_from_scrap();
            return;
        case KeyCode::CtrlY:
            editor_.delete_line();
            return;
        case KeyCode::CtrlZ:
            editor_.undo();
            return;
        case KeyCode::CtrlF:
            open_dialog(DialogKind::Search, "SEARCH", editor_.last_search());
            return;
        case KeyCode::CtrlH:
            open_dialog(DialogKind::Replace, "REPLACE", editor_.last_search());
            return;
        case KeyCode::CtrlP:
            open_dialog(DialogKind::PrintPreview, "PRINT PREVIEW");
            return;
        case KeyCode::Insert:
            editor_.toggle_overtype();
            editor_.set_status_message(editor_.overtype() ? "OVERTYPE mode ON." : "INSERT mode ON.");
            return;
        case KeyCode::Left:
            editor_.move_left(false);
            return;
        case KeyCode::Right:
            editor_.move_right(false);
            return;
        case KeyCode::Up:
            editor_.move_up(false);
            return;
        case KeyCode::Down:
            editor_.move_down(false);
            return;
        case KeyCode::Home:
            editor_.move_home(false);
            return;
        case KeyCode::End:
            editor_.move_end(false);
            return;
        case KeyCode::ShiftLeft:
            editor_.move_left(true);
            return;
        case KeyCode::ShiftRight:
            editor_.move_right(true);
            return;
        case KeyCode::ShiftUp:
            editor_.move_up(true);
            return;
        case KeyCode::ShiftDown:
            editor_.move_down(true);
            return;
        case KeyCode::ShiftHome:
            editor_.move_home(true);
            return;
        case KeyCode::ShiftEnd:
            editor_.move_end(true);
            return;
        case KeyCode::PageUp:
            editor_.move_page_up(body_h, false);
            return;
        case KeyCode::PageDown:
            editor_.move_page_down(body_h, false);
            return;
        case KeyCode::Enter:
            editor_.insert_newline();
            return;
        case KeyCode::Tab:
            editor_.insert_tab();
            return;
        case KeyCode::Backspace:
            editor_.backspace();
            return;
        case KeyCode::Delete:
            editor_.delete_char();
            return;
        case KeyCode::Char:
            editor_.insert_char(ev.ch);
            return;
        default:
            return;
    }
}

void App::open_submenu(const std::string& name, std::vector<MenuItem> items) {
    in_submenu_ = true;
    submenu_name_ = name;
    submenu_items_ = std::move(items);
    submenu_index_ = 0;
}

void App::handle_menu_key(const KeyEvent& ev) {
    switch (ev.code) {
        case KeyCode::Escape:
            mode_ = AppMode::Editing;
            return;
        case KeyCode::Left:
            menu_index_ = (menu_index_ + static_cast<int>(top_menu_.size()) - 1) % static_cast<int>(top_menu_.size());
            return;
        case KeyCode::Right:
        case KeyCode::Tab:
            menu_index_ = (menu_index_ + 1) % static_cast<int>(top_menu_.size());
            return;
        case KeyCode::Enter:
            execute_menu_item(menu_index_);
            return;
        case KeyCode::Char: {
            char uc = static_cast<char>(std::toupper(static_cast<unsigned char>(ev.ch)));
            for (int i = 0; i < static_cast<int>(top_menu_.size()); ++i) {
                if (top_menu_[i].hotkey == uc) {
                    menu_index_ = i;
                    execute_menu_item(i);
                    return;
                }
            }
            return;
        }
        default:
            return;
    }
}

void App::handle_submenu_key(const KeyEvent& ev) {
    switch (ev.code) {
        case KeyCode::Escape:
            in_submenu_ = false;
            return;
        case KeyCode::Left:
            submenu_index_ = (submenu_index_ + static_cast<int>(submenu_items_.size()) - 1) %
                             static_cast<int>(submenu_items_.size());
            return;
        case KeyCode::Right:
        case KeyCode::Tab:
            submenu_index_ = (submenu_index_ + 1) % static_cast<int>(submenu_items_.size());
            return;
        case KeyCode::Enter:
            execute_submenu_item(submenu_name_, submenu_index_);
            return;
        case KeyCode::Char: {
            char uc = static_cast<char>(std::toupper(static_cast<unsigned char>(ev.ch)));
            for (int i = 0; i < static_cast<int>(submenu_items_.size()); ++i) {
                if (submenu_items_[i].hotkey == uc) {
                    submenu_index_ = i;
                    execute_submenu_item(submenu_name_, i);
                    return;
                }
            }
            return;
        }
        default:
            return;
    }
}

void App::execute_menu_item(int index) {
    const std::string& label = top_menu_[index].label;
    if (label == "Alpha") {
        mode_ = AppMode::Editing;
    } else if (label == "Copy") {
        editor_.copy_to_scrap();
        mode_ = AppMode::Editing;
    } else if (label == "Delete") {
        editor_.cut_to_scrap();
        mode_ = AppMode::Editing;
    } else if (label == "Format") {
        open_submenu("Format", {
            {"Bold",      'B', "Toggle Bold on selection or typing cursor."},
            {"Italic",    'I', "Toggle Italic on selection or typing cursor."},
            {"Underline", 'U', "Toggle Underline on selection or typing cursor."},
            {"Strike",    'S', "Toggle Strikethrough."},
            {"Clear",     'K', "Remove all character formatting."},
            {"Left",      'L', "Align paragraph Left."},
            {"Center",    'C', "Align paragraph Center."},
            {"Right",     'R', "Align paragraph Right."},
            {"Justify",   'J', "Justify paragraph."},
            {"Margins",   'M', "Configure left/right margins."},
        });
    } else if (label == "Help") {
        mode_ = AppMode::Help;
    } else if (label == "Insert") {
        open_submenu("Insert", {
            {"Scrap", 'S', "Insert contents of scrap at cursor."},
            {"PageBreak", 'P', "Toggle page break before current paragraph."},
        });
    } else if (label == "Jump") {
        open_dialog(DialogKind::GotoLine, "JUMP TO LINE", std::to_string(editor_.cursor().line + 1));
    } else if (label == "Options") {
        open_submenu("Options", {
            {"Ruler", 'R', "Toggle ruler bar."},
            {"Theme", 'T', "Cycle Blue / Monochrome / Amber CRT theme."},
            {"Stats", 'S', "Show word/line/character/page count."},
            {"About", 'A', "About DOSWord."},
        });
    } else if (label == "Print") {
        open_dialog(DialogKind::PrintPreview, "PRINT PREVIEW");
    } else if (label == "Quit") {
        if (editor_.document().dirty()) {
            open_dialog(DialogKind::ConfirmQuit, "QUIT DOSWORD");
        } else {
            quit_ = true;
        }
    } else if (label == "Replace") {
        open_dialog(DialogKind::Replace, "REPLACE", editor_.last_search());
    } else if (label == "Search") {
        open_dialog(DialogKind::Search, "SEARCH", editor_.last_search());
    } else if (label == "Transfer") {
        open_submenu("Transfer", {
            {"Load",   'L', "Load a .dwd or .txt document from disk."},
            {"Save",   'S', "Save document to current filename."},
            {"SaveAs", 'A', "Save document under a new filename."},
            {"Clear",  'C', "Clear document and start fresh."},
        });
    } else if (label == "Undo") {
        editor_.undo();
        mode_ = AppMode::Editing;
    }
}

void App::execute_submenu_item(const std::string& menu, int index) {
    const std::string& label = submenu_items_[index].label;
    in_submenu_ = false;
    mode_ = AppMode::Editing;

    if (menu == "Format") {
        if (label == "Bold") editor_.toggle_attr(CharAttr::Bold);
        else if (label == "Italic") editor_.toggle_attr(CharAttr::Italic);
        else if (label == "Underline") editor_.toggle_attr(CharAttr::Underline);
        else if (label == "Strike") editor_.toggle_attr(CharAttr::Strike);
        else if (label == "Clear") editor_.clear_attrs();
        else if (label == "Left") editor_.set_alignment(Alignment::Left);
        else if (label == "Center") editor_.set_alignment(Alignment::Center);
        else if (label == "Right") editor_.set_alignment(Alignment::Right);
        else if (label == "Justify") editor_.set_alignment(Alignment::Justify);
        else if (label == "Margins") {
            open_dialog(DialogKind::Margins, "MARGINS",
                        std::to_string(editor_.document().left_margin()),
                        std::to_string(editor_.document().right_margin()));
        }
    } else if (menu == "Insert") {
        if (label == "Scrap") editor_.paste_from_scrap();
        else if (label == "PageBreak") editor_.toggle_page_break();
    } else if (menu == "Options") {
        if (label == "Ruler") {
            show_ruler_ = !show_ruler_;
            editor_.set_status_message(show_ruler_ ? "Ruler ON." : "Ruler OFF.");
        } else if (label == "Theme") {
            cycle_theme();
        } else if (label == "Stats") {
            open_dialog(DialogKind::WordCount, "DOCUMENT STATISTICS");
        } else if (label == "About") {
            open_dialog(DialogKind::About, "ABOUT DOSWORD");
        }
    } else if (menu == "Transfer") {
        if (label == "Load") {
            open_dialog(DialogKind::OpenFile, "TRANSFER LOAD");
        } else if (label == "Save") {
            if (editor_.document().filepath().empty()) {
                open_dialog(DialogKind::SaveAs, "TRANSFER SAVE AS");
            } else {
                std::string err;
                if (editor_.document().save_to_file(editor_.document().filepath(), err)) {
                    editor_.document().set_dirty(false);
                    editor_.set_status_message("Saved " + editor_.document().filepath());
                } else {
                    editor_.set_status_message(err);
                }
            }
        } else if (label == "SaveAs") {
            open_dialog(DialogKind::SaveAs, "TRANSFER SAVE AS", editor_.document().filepath());
        } else if (label == "Clear") {
            editor_.reset_document();
        }
    }
}

void App::open_dialog(DialogKind kind, const std::string& title, const std::string& initial1,
                      const std::string& initial2) {
    mode_ = AppMode::Dialog;
    dialog_kind_ = kind;
    dialog_title_ = title;
    dialog_input1_ = initial1;
    dialog_input2_ = initial2;
    dialog_field_ = 0;
}

void App::close_dialog() {
    dialog_kind_ = DialogKind::None;
    mode_ = AppMode::Editing;
}

void App::handle_dialog_key(const KeyEvent& ev) {
    if (ev.code == KeyCode::Escape) {
        close_dialog();
        return;
    }

    if (dialog_kind_ == DialogKind::ConfirmQuit) {
        if (ev.code == KeyCode::Char) {
            char uc = static_cast<char>(std::toupper(static_cast<unsigned char>(ev.ch)));
            if (uc == 'Y') {
                quit_ = true;
            } else if (uc == 'N') {
                close_dialog();
            }
        } else if (ev.code == KeyCode::Enter) {
            quit_ = true;
        }
        return;
    }

    if (dialog_kind_ == DialogKind::About || dialog_kind_ == DialogKind::WordCount ||
        dialog_kind_ == DialogKind::PrintPreview || dialog_kind_ == DialogKind::Message) {
        if (ev.code == KeyCode::Enter || ev.code == KeyCode::Char) {
            close_dialog();
        }
        return;
    }

    bool two_field = (dialog_kind_ == DialogKind::Replace || dialog_kind_ == DialogKind::Margins);
    if (ev.code == KeyCode::Tab || ev.code == KeyCode::Down || ev.code == KeyCode::Up) {
        if (two_field) dialog_field_ = 1 - dialog_field_;
        return;
    }
    if (ev.code == KeyCode::Enter) {
        submit_dialog();
        return;
    }
    if (ev.code == KeyCode::Backspace) {
        std::string& target = (dialog_field_ == 0) ? dialog_input1_ : dialog_input2_;
        if (!target.empty()) target.pop_back();
        return;
    }
    if (ev.code == KeyCode::Char) {
        std::string& target = (dialog_field_ == 0) ? dialog_input1_ : dialog_input2_;
        if (target.size() < 64) target.push_back(ev.ch);
        return;
    }
}

void App::submit_dialog() {
    switch (dialog_kind_) {
        case DialogKind::OpenFile: {
            if (!dialog_input1_.empty()) {
                std::string err;
                if (editor_.document().load_from_file(dialog_input1_, err)) {
                    editor_.set_cursor({0, 0}, false);
                    editor_.set_status_message("Loaded " + dialog_input1_);
                } else {
                    editor_.set_status_message(err);
                }
            }
            break;
        }
        case DialogKind::SaveAs: {
            if (!dialog_input1_.empty()) {
                std::string err;
                if (editor_.document().save_to_file(dialog_input1_, err)) {
                    editor_.document().set_filepath(dialog_input1_);
                    editor_.document().set_dirty(false);
                    editor_.set_status_message("Saved " + dialog_input1_);
                } else {
                    editor_.set_status_message(err);
                }
            }
            break;
        }
        case DialogKind::Search: {
            if (!dialog_input1_.empty()) {
                editor_.set_last_search(dialog_input1_, dialog_case_sensitive_);
                DocPos ms, me;
                if (editor_.document().find_next(dialog_input1_, editor_.cursor(),
                                                 dialog_case_sensitive_, ms, me)) {
                    editor_.set_cursor(ms, false);
                    editor_.set_cursor(me, true);
                    editor_.set_status_message("Found \"" + dialog_input1_ + "\" at line " +
                                               std::to_string(ms.line + 1) + ".");
                } else {
                    editor_.set_status_message("Not found: \"" + dialog_input1_ + "\".");
                }
            }
            break;
        }
        case DialogKind::Replace: {
            if (!dialog_input1_.empty()) {
                editor_.push_undo();
                std::size_t n = editor_.document().replace_all(dialog_input1_, dialog_input2_,
                                                               dialog_case_sensitive_);
                editor_.set_status_message("Replaced " + std::to_string(n) + " occurrence(s).");
            }
            break;
        }
        case DialogKind::GotoLine: {
            try {
                std::size_t ln = static_cast<std::size_t>(std::stoul(dialog_input1_));
                editor_.goto_line(ln);
            } catch (...) {
                editor_.set_status_message("Invalid line number.");
            }
            break;
        }
        case DialogKind::Margins: {
            try {
                int l = std::stoi(dialog_input1_);
                int r = std::stoi(dialog_input2_);
                editor_.document().set_margins(l, r);
                editor_.set_status_message("Margins updated: " +
                    std::to_string(editor_.document().left_margin()) + " .. " +
                    std::to_string(editor_.document().right_margin()));
            } catch (...) {
                editor_.set_status_message("Invalid margin values.");
            }
            break;
        }
        default:
            break;
    }
    close_dialog();
}

void App::handle_help_key(const KeyEvent& ev) {
    if (ev.code == KeyCode::Escape || ev.code == KeyCode::Enter ||
        ev.code == KeyCode::F1 || ev.code == KeyCode::Char) {
        mode_ = AppMode::Editing;
    }
}

void App::cycle_theme() {
    switch (theme_) {
        case DosTheme::ClassicBlue:
            theme_ = DosTheme::Monochrome;
            editor_.set_status_message("Theme: Monochrome (MDA/Hercules).");
            break;
        case DosTheme::Monochrome:
            theme_ = DosTheme::Amber;
            editor_.set_status_message("Theme: Amber CRT.");
            break;
        case DosTheme::Amber:
            theme_ = DosTheme::ClassicBlue;
            editor_.set_status_message("Theme: Classic Blue (Word 5.0).");
            break;
    }
}

std::string App::format_attr_flags() const {
    CharAttr a = editor_.typing_attr();
    std::string out;
    out.push_back(has_attr(a, CharAttr::Bold) ? 'B' : '-');
    out.push_back(has_attr(a, CharAttr::Italic) ? 'I' : '-');
    out.push_back(has_attr(a, CharAttr::Underline) ? 'U' : '-');
    out.push_back(has_attr(a, CharAttr::Strike) ? 'S' : '-');
    return out;
}

void App::render_frame(Screen& screen) const {
    ThemePalette pal = get_palette(theme_);
    screen.clear(pal.text);

    draw_document_frame(screen, pal);
    draw_command_menu(screen, pal);
    draw_status_bar(screen, pal);

    if (mode_ == AppMode::Dialog) {
        draw_dialog(screen, pal);
    } else if (mode_ == AppMode::Help) {
        draw_help_overlay(screen, pal);
    }
}

void App::draw_document_frame(Screen& screen, const ThemePalette& pal) const {
    int w = screen.cols();
    int h = screen.rows();
    int doc_h = h - 3; // bottom 3 rows: menu, hint/message, status
    if (doc_h < 5) doc_h = 5;

    screen.draw_double_box(0, 0, w, doc_h, pal.border, pal.text);

    // Title in top border
    std::string title = " " + editor_.document().filename();
    if (editor_.document().dirty()) title += " *";
    title += " ";
    int tx = std::max(2, (w - static_cast<int>(title.size())) / 2);
    screen.put_text(tx, 0, title, pal.title, true);

    // Window indicator on top-left
    screen.put_text(2, 0, " [1] ", pal.border, true);

    int inner_x = 1;
    int inner_w = std::max(10, w - 2);
    int body_start_y = 1;
    int body_h = doc_h - 2;

    if (show_ruler_) {
        draw_ruler(screen, pal, inner_x, 1, inner_w);
        body_start_y = 2;
        body_h = doc_h - 3;
    }

    draw_document_body(screen, pal, inner_x, body_start_y, inner_w, body_h);
}

void App::draw_ruler(Screen& screen, const ThemePalette& pal, int inner_x, int y, int inner_w) const {
    int lm = editor_.document().left_margin();
    int rm = editor_.document().right_margin();
    int tw = editor_.document().tab_width();

    for (int col = 0; col < inner_w; ++col) {
        std::string g = "\u00b7"; // ·
        if (col == lm) {
            g = "[";
        } else if (col == rm) {
            g = "]";
        } else if (col % 10 == 0 && col > 0) {
            char buf[4];
            std::snprintf(buf, sizeof(buf), "%d", (col / 10) % 10);
            g = buf;
        } else if (col % tw == 0 && col > 0) {
            g = "T";
        }
        screen.put_cell(inner_x + col, y, g, pal.ruler);
    }
}

void App::draw_document_body(Screen& screen, const ThemePalette& pal, int inner_x, int start_y,
                             int inner_w, int body_h) const {
    const Document& doc = editor_.document();
    int lm = std::min(doc.left_margin(), inner_w / 3);
    int wrap_w = std::max(10, std::min(doc.right_margin() - lm, inner_w - lm));
    auto& mutable_editor = const_cast<Editor&>(editor_);
    mutable_editor.ensure_cursor_visible(body_h, wrap_w);
    auto rows = doc.line_count() ? editor_.build_visual_rows(wrap_w) : std::vector<VisualRow>{};

    int cur_vcol = 0;
    std::size_t cur_vrow = editor_.cursor_visual_row(rows, cur_vcol);
    std::size_t scroll = editor_.scroll_row();
    int tab_w = doc.tab_width();

    // Right scrollbar on border
    if (rows.size() > static_cast<std::size_t>(body_h) && body_h >= 3) {
        int sb_x = screen.cols() - 1;
        screen.put_cell(sb_x, start_y, "\u25b2", pal.scrollbar); // ▲
        screen.put_cell(sb_x, start_y + body_h - 1, "\u25bc", pal.scrollbar); // ▼
        for (int i = 1; i < body_h - 1; ++i) {
            screen.put_cell(sb_x, start_y + i, "\u2591", pal.scrollbar); // ░
        }
        int track = body_h - 2;
        int thumb = static_cast<int>(
            (static_cast<double>(scroll) / static_cast<double>(rows.size() - 1)) * (track - 1));
        thumb = std::clamp(thumb, 0, track - 1);
        screen.put_cell(sb_x, start_y + 1 + thumb, "\u2588", pal.scrollbar); // █
    }

    DocPos sel_s = editor_.selection().start();
    DocPos sel_e = editor_.selection().end();
    bool has_sel = !editor_.selection().empty();

    int screen_cx = inner_x + lm;
    int screen_cy = start_y;

    for (int r = 0; r < body_h; ++r) {
        std::size_t idx = scroll + static_cast<std::size_t>(r);
        int y = start_y + r;

        if (idx >= rows.size()) {
            if (idx == rows.size()) {
                screen.put_cell(inner_x + lm, y, "\u2666", pal.diamond); // ♦ end-of-doc marker
            }
            continue;
        }

        const VisualRow& vr = rows[idx];
        const Paragraph& p = doc.paragraph(vr.para_index);

        if (vr.page_break_before) {
            int px = inner_x;
            for (int c = 0; c < inner_w; ++c) {
                screen.put_cell(px + c, y, "\u00b7", pal.page_break);
            }
            std::string pb_lbl = " Page Break ";
            screen.put_text(inner_x + std::max(0, (inner_w - static_cast<int>(pb_lbl.size())) / 2),
                            y, pb_lbl, pal.page_break);
            continue;
        }

        int align_off = 0;
        int row_w = static_cast<int>(vr.display_width);
        if (vr.align == Alignment::Center && row_w < wrap_w) {
            align_off = (wrap_w - row_w) / 2;
        } else if (vr.align == Alignment::Right && row_w < wrap_w) {
            align_off = wrap_w - row_w;
        }

        int vcol = 0;
        for (std::size_t c = vr.start_col; c < vr.end_col && c < p.chars.size(); ++c) {
            const StyledChar& sc = p.chars[c];
            DocPos dpos{vr.para_index, c};
            bool selected = has_sel && dpos >= sel_s && dpos < sel_e;
            ColorPair cp = selected ? pal.selection : (has_attr(sc.attr, CharAttr::Bold) ? pal.bold_text : pal.text);
            bool bold = has_attr(sc.attr, CharAttr::Bold);
            bool italic = has_attr(sc.attr, CharAttr::Italic);
            bool underline = has_attr(sc.attr, CharAttr::Underline);

            if (sc.ch == '\t') {
                int step = tab_w - (vcol % tab_w);
                for (int k = 0; k < step; ++k) {
                    screen.put_char(inner_x + lm + align_off + vcol + k, y, ' ', cp, bold, italic, underline);
                }
                vcol += step;
            } else {
                screen.put_char(inner_x + lm + align_off + vcol, y, sc.ch, cp, bold, italic, underline);
                vcol++;
            }
        }

        if (idx == cur_vrow) {
            screen_cx = std::min(inner_x + inner_w - 1, inner_x + lm + align_off + cur_vcol);
            screen_cy = y;
        }
    }

    screen.set_cursor(screen_cx, screen_cy, mode_ == AppMode::Editing);
}

void App::draw_command_menu(Screen& screen, const ThemePalette& pal) const {
    int w = screen.cols();
    int y_menu = screen.rows() - 3;
    int y_msg = screen.rows() - 2;

    screen.fill_rect(0, y_menu, w, 1, " ", pal.menu_bar);
    screen.fill_rect(0, y_msg, w, 1, " ", pal.message_bar);

    if (mode_ == AppMode::Menu && in_submenu_) {
        std::string prefix = submenu_name_ + ": ";
        screen.put_text(0, y_menu, prefix, pal.menu_hotkey, true);
        int x = static_cast<int>(prefix.size());
        for (int i = 0; i < static_cast<int>(submenu_items_.size()); ++i) {
            bool active = (i == submenu_index_);
            ColorPair cp = active ? pal.menu_active : pal.menu_bar;
            std::string lbl = " " + submenu_items_[i].label + " ";
            screen.put_text(x, y_menu, lbl, cp, active);
            if (!active) {
                screen.put_char(x + 1, y_menu, submenu_items_[i].hotkey, pal.menu_hotkey, true);
            }
            x += static_cast<int>(lbl.size()) + 1;
        }
        screen.put_text(0, y_msg, submenu_items_[submenu_index_].hint, pal.message_bar);
        return;
    }

    std::string prefix = "COMMAND: ";
    screen.put_text(0, y_menu, prefix, pal.menu_hotkey, true);
    int x = static_cast<int>(prefix.size());
    for (int i = 0; i < static_cast<int>(top_menu_.size()); ++i) {
        if (x + static_cast<int>(top_menu_[i].label.size()) + 1 >= w) break;
        bool active = (mode_ == AppMode::Menu && i == menu_index_);
        ColorPair cp = active ? pal.menu_active : pal.menu_bar;
        std::string lbl = top_menu_[i].label;
        screen.put_text(x, y_menu, lbl, cp, active);
        if (!active && !lbl.empty()) {
            screen.put_char(x, y_menu, lbl[0], pal.menu_hotkey, true);
        }
        x += static_cast<int>(lbl.size()) + 2;
    }

    if (mode_ == AppMode::Menu) {
        screen.put_text(0, y_msg, top_menu_[menu_index_].hint, pal.message_bar);
    } else {
        screen.put_text(0, y_msg, editor_.status_message(), pal.message_bar);
    }
}

void App::draw_status_bar(Screen& screen, const ThemePalette& pal) const {
    int w = screen.cols();
    int y = screen.rows() - 1;
    screen.fill_rect(0, y, w, 1, " ", pal.status_bar);

    const auto& doc = editor_.document();
    std::size_t pg = 1 + (editor_.cursor().line / static_cast<std::size_t>(std::max(1, doc.lines_per_page())));
    std::string left = " Pg " + std::to_string(pg) +
                       "  Ln " + std::to_string(editor_.cursor().line + 1) +
                       "  Co " + std::to_string(editor_.cursor().col + 1) +
                       "   {" + (editor_.has_scrap() ? "scrap" : " ") + "}";
    screen.put_text(0, y, left, pal.status_bar);

    std::string right = " " + format_attr_flags() +
                        "  " + (editor_.overtype() ? "OVR" : "INS") +
                        (editor_.extend_mode() ? "  EXT" : "") +
                        "  " + doc.filename() + (doc.dirty() ? "*" : "") + " ";
    int rx = std::max(0, w - static_cast<int>(right.size()));
    screen.put_text(rx, y, right, pal.status_bar, true);
}

void App::draw_dialog(Screen& screen, const ThemePalette& pal) const {
    int dw = std::min(60, screen.cols() - 4);
    int dh = (dialog_kind_ == DialogKind::PrintPreview) ? std::min(18, screen.rows() - 4) : 10;
    if (dialog_kind_ == DialogKind::WordCount || dialog_kind_ == DialogKind::About) dh = 11;
    int dx = (screen.cols() - dw) / 2;
    int dy = (screen.rows() - dh) / 2;

    screen.draw_shadow(dx, dy, dw, dh, pal.shadow);
    screen.draw_double_box(dx, dy, dw, dh, pal.dialog_border, pal.dialog_bg);
    screen.put_text(dx + 2, dy, " " + dialog_title_ + " ", pal.title, true);

    if (dialog_kind_ == DialogKind::OpenFile || dialog_kind_ == DialogKind::SaveAs ||
        dialog_kind_ == DialogKind::Search || dialog_kind_ == DialogKind::GotoLine) {
        std::string label = "Value:";
        if (dialog_kind_ == DialogKind::OpenFile || dialog_kind_ == DialogKind::SaveAs) label = "Filename (.dwd or .txt):";
        if (dialog_kind_ == DialogKind::Search) label = "Search for:";
        if (dialog_kind_ == DialogKind::GotoLine) label = "Line number:";
        screen.put_text(dx + 3, dy + 2, label, pal.dialog_bg);
        int field_w = dw - 6;
        screen.fill_rect(dx + 3, dy + 4, field_w, 1, " ", pal.dialog_input);
        screen.put_text(dx + 3, dy + 4, dialog_input1_, pal.dialog_input, true);
        screen.put_text(dx + 3, dy + dh - 2, "[Enter] OK    [Esc] Cancel", pal.dialog_btn);
        screen.set_cursor(dx + 3 + std::min(field_w - 1, static_cast<int>(dialog_input1_.size())), dy + 4, true);
    } else if (dialog_kind_ == DialogKind::Replace || dialog_kind_ == DialogKind::Margins) {
        std::string l1 = (dialog_kind_ == DialogKind::Replace) ? "Find:" : "Left margin:";
        std::string l2 = (dialog_kind_ == DialogKind::Replace) ? "Replace with:" : "Right margin:";
        int field_w = dw - 6;
        screen.put_text(dx + 3, dy + 2, l1, pal.dialog_bg);
        screen.fill_rect(dx + 3, dy + 3, field_w, 1, " ", pal.dialog_input);
        screen.put_text(dx + 3, dy + 3, dialog_input1_, pal.dialog_input, dialog_field_ == 0);
        screen.put_text(dx + 3, dy + 5, l2, pal.dialog_bg);
        screen.fill_rect(dx + 3, dy + 6, field_w, 1, " ", pal.dialog_input);
        screen.put_text(dx + 3, dy + 6, dialog_input2_, pal.dialog_input, dialog_field_ == 1);
        screen.put_text(dx + 3, dy + dh - 2, "[Tab] Next Field  [Enter] OK  [Esc] Cancel", pal.dialog_btn);
        int cy = (dialog_field_ == 0) ? (dy + 3) : (dy + 6);
        const std::string& cur = (dialog_field_ == 0) ? dialog_input1_ : dialog_input2_;
        screen.set_cursor(dx + 3 + std::min(field_w - 1, static_cast<int>(cur.size())), cy, true);
    } else if (dialog_kind_ == DialogKind::ConfirmQuit) {
        screen.put_text(dx + 3, dy + 3, "Document has unsaved changes.", pal.dialog_bg, true);
        screen.put_text(dx + 3, dy + 5, "Quit anyway? (Y / N)", pal.dialog_bg);
        screen.set_cursor(dx + 3, dy + 5, false);
    } else if (dialog_kind_ == DialogKind::WordCount) {
        DocumentStats st = editor_.document().stats();
        screen.put_text(dx + 4, dy + 2, "File:       " + editor_.document().filename(), pal.dialog_bg);
        screen.put_text(dx + 4, dy + 3, "Pages:      " + std::to_string(st.pages), pal.dialog_bg);
        screen.put_text(dx + 4, dy + 4, "Lines:      " + std::to_string(st.lines), pal.dialog_bg);
        screen.put_text(dx + 4, dy + 5, "Words:      " + std::to_string(st.words), pal.dialog_bg);
        screen.put_text(dx + 4, dy + 6, "Characters: " + std::to_string(st.chars), pal.dialog_bg);
        screen.put_text(dx + 4, dy + dh - 2, "Press Enter or Esc to close.", pal.dialog_btn);
        screen.set_cursor(dx, dy, false);
    } else if (dialog_kind_ == DialogKind::About) {
        screen.put_text(dx + 4, dy + 2, "DOSWord 5.0 Clone", pal.dialog_bg, true);
        screen.put_text(dx + 4, dy + 4, "Inspired by Microsoft Word for MS-DOS 5.0.", pal.dialog_bg);
        screen.put_text(dx + 4, dy + 5, "Zero-dependency C++20 TUI word processor.", pal.dialog_bg);
        screen.put_text(dx + 4, dy + 6, "Supports .dwd rich markup and plain .txt.", pal.dialog_bg);
        screen.put_text(dx + 4, dy + dh - 2, "Press Enter or Esc to close.", pal.dialog_btn);
        screen.set_cursor(dx, dy, false);
    } else if (dialog_kind_ == DialogKind::PrintPreview) {
        screen.put_text(dx + 3, dy + 2, "Page 1 of " + std::to_string(editor_.document().stats().pages),
                        pal.dialog_bg, true);
        int max_lines = dh - 5;
        for (int i = 0; i < max_lines && static_cast<std::size_t>(i) < editor_.document().line_count(); ++i) {
            std::string line = editor_.document().paragraph(static_cast<std::size_t>(i)).plain_text();
            if (static_cast<int>(line.size()) > dw - 6) line.resize(static_cast<std::size_t>(dw - 6));
            screen.put_text(dx + 3, dy + 3 + i, line, pal.dialog_bg);
        }
        screen.put_text(dx + 3, dy + dh - 2, "Press Enter or Esc to close preview.", pal.dialog_btn);
        screen.set_cursor(dx, dy, false);
    }
}

void App::draw_help_overlay(Screen& screen, const ThemePalette& pal) const {
    int dw = std::min(68, screen.cols() - 4);
    int dh = std::min(20, screen.rows() - 2);
    int dx = (screen.cols() - dw) / 2;
    int dy = (screen.rows() - dh) / 2;

    screen.draw_shadow(dx, dy, dw, dh, pal.shadow);
    screen.draw_double_box(dx, dy, dw, dh, pal.dialog_border, pal.dialog_bg);
    screen.put_text(dx + 2, dy, " DOSWORD 5.0 HELP ", pal.title, true);

    const std::vector<std::string> lines = {
        "ESC              Open / close Command Menu (Arrows or Hotkey)",
        "F1               Show this Help screen",
        "F2 / Ctrl+S      Save document (.dwd preserves formatting)",
        "F3 / F4 / Ctrl+F Find Next / Search",
        "F5 / Ctrl+O      Load document from disk",
        "F6 / Ctrl+G      Jump to line number",
        "F7               Document statistics (Word/Char/Page count)",
        "F8               Toggle EXTEND selection mode",
        "F9               Toggle ruler bar",
        "F10              Cycle theme (Classic Blue / Mono / Amber)",
        "Alt+B / Ctrl+B   Toggle Bold        Alt+I  Toggle Italic",
        "Alt+U / Ctrl+U   Toggle Underline   Alt+S  Toggle Strike",
        "Alt+L/C/R/J      Align Left / Center / Right / Justify",
        "Ctrl+C/X/V       Copy / Cut / Paste via Scrap",
        "Ctrl+Y           Delete current line to Scrap",
        "Ctrl+Z           Undo last edit     Ctrl+Q / Alt+X  Quit",
    };

    for (int i = 0; i < static_cast<int>(lines.size()) && i + 2 < dh - 2; ++i) {
        std::string s = lines[i];
        if (static_cast<int>(s.size()) > dw - 4) s.resize(static_cast<std::size_t>(dw - 4));
        screen.put_text(dx + 2, dy + 2 + i, s, pal.dialog_bg);
    }
    screen.put_text(dx + 2, dy + dh - 2, "Press any key to return to document.", pal.dialog_btn);
    screen.set_cursor(dx, dy, false);
}

} // namespace dosword
