#pragma once

#include "dosword/document.hpp"
#include "dosword/types.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace dosword {

struct UndoSnapshot {
    std::vector<Paragraph> paragraphs;
    DocPos cursor;
    CharAttr typing_attr;
};

struct VisualRow {
    std::size_t para_index = 0;
    std::size_t start_col = 0;
    std::size_t end_col = 0; // exclusive
    std::size_t display_width = 0;
    Alignment align = Alignment::Left;
    bool page_break_before = false;
    bool is_spacing_blank = false;
};

class Editor {
public:
    Editor();

    Document& document() { return doc_; }
    const Document& document() const { return doc_; }

    DocPos cursor() const { return cursor_; }
    void set_cursor(DocPos pos, bool extend_selection = false);

    const Selection& selection() const { return sel_; }
    void clear_selection();
    void select_all();
    void toggle_extend_mode();
    bool extend_mode() const { return extend_mode_; }

    bool overtype() const { return overtype_; }
    void toggle_overtype() { overtype_ = !overtype_; }

    CharAttr typing_attr() const { return typing_attr_; }
    void toggle_attr(CharAttr flag);
    void clear_attrs();
    void set_alignment(Alignment align);
    void toggle_double_spacing();
    void toggle_page_break();

    void insert_char(char ch);
    void insert_tab();
    void insert_newline();
    void backspace();
    void delete_char();
    void delete_line();

    void move_left(bool extend = false);
    void move_right(bool extend = false);
    void move_up(bool extend = false);
    void move_down(bool extend = false);
    void move_home(bool extend = false);
    void move_end(bool extend = false);
    void move_page_up(int page_rows, bool extend = false);
    void move_page_down(int page_rows, bool extend = false);
    void goto_line(std::size_t one_based_line);

    void copy_to_scrap();
    void cut_to_scrap();
    void paste_from_scrap();
    bool has_scrap() const { return !scrap_.empty(); }
    const std::vector<Paragraph>& scrap() const { return scrap_; }

    void push_undo();
    bool undo();
    bool can_undo() const { return !undo_stack_.empty(); }

    void reset_document();

    // Word-wrap layout helper for screen rendering and vertical motion.
    std::vector<VisualRow> build_visual_rows(int wrap_width) const;
    std::size_t cursor_visual_row(const std::vector<VisualRow>& rows, int& out_visual_col) const;

    std::size_t scroll_row() const { return scroll_row_; }
    void ensure_cursor_visible(int viewport_rows, int wrap_width);

    const std::string& status_message() const { return status_message_; }
    void set_status_message(const std::string& msg) { status_message_ = msg; }

    void set_last_search(const std::string& q, bool cs) {
        last_search_ = q;
        last_case_sensitive_ = cs;
    }
    const std::string& last_search() const { return last_search_; }
    bool last_case_sensitive() const { return last_case_sensitive_; }
    bool find_next();

private:
    void delete_selection_if_any();
    void sync_typing_attr_to_cursor();

    Document doc_;
    DocPos cursor_;
    Selection sel_;
    bool extend_mode_ = false;
    bool overtype_ = false;
    CharAttr typing_attr_ = CharAttr::None;
    std::vector<Paragraph> scrap_;
    std::vector<UndoSnapshot> undo_stack_;
    static constexpr std::size_t kMaxUndo = 64;
    std::size_t scroll_row_ = 0;
    std::string status_message_;
    std::string last_search_;
    bool last_case_sensitive_ = false;
};

} // namespace dosword
