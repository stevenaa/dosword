#include "dosword/editor.hpp"

#include <algorithm>

namespace dosword {

Editor::Editor() {
    reset_document();
}

void Editor::reset_document() {
    doc_.clear();
    cursor_ = {0, 0};
    sel_ = Selection{};
    extend_mode_ = false;
    overtype_ = false;
    typing_attr_ = CharAttr::None;
    undo_stack_.clear();
    scroll_row_ = 0;
    status_message_ = "Press ESC for Command Menu, F1 for Help.";
}

void Editor::push_undo() {
    if (undo_stack_.size() >= kMaxUndo) {
        undo_stack_.erase(undo_stack_.begin());
    }
    undo_stack_.push_back(UndoSnapshot{doc_.paragraphs(), cursor_, typing_attr_});
}

bool Editor::undo() {
    if (undo_stack_.empty()) {
        status_message_ = "Nothing to undo.";
        return false;
    }
    UndoSnapshot snap = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    doc_.set_paragraphs(std::move(snap.paragraphs));
    cursor_ = doc_.clamp(snap.cursor);
    typing_attr_ = snap.typing_attr;
    clear_selection();
    status_message_ = "Undid last change.";
    return true;
}

void Editor::clear_selection() {
    sel_.active_flag = false;
    sel_.anchor = cursor_;
    sel_.active = cursor_;
    extend_mode_ = false;
}

void Editor::toggle_extend_mode() {
    extend_mode_ = !extend_mode_;
    if (extend_mode_) {
        sel_.active_flag = true;
        sel_.anchor = cursor_;
        sel_.active = cursor_;
        status_message_ = "EXTEND selection ON (F8 to finish).";
    } else {
        status_message_ = "EXTEND selection OFF.";
    }
}

void Editor::select_all() {
    sel_.active_flag = true;
    sel_.anchor = {0, 0};
    std::size_t last_ln = doc_.line_count() - 1;
    sel_.active = {last_ln, doc_.paragraph(last_ln).length()};
    cursor_ = sel_.active;
    status_message_ = "Selected entire document.";
}

void Editor::set_cursor(DocPos pos, bool extend_selection) {
    pos = doc_.clamp(pos);
    bool ext = extend_selection || extend_mode_;
    if (ext) {
        if (!sel_.active_flag) {
            sel_.active_flag = true;
            sel_.anchor = cursor_;
        }
        sel_.active = pos;
    } else {
        sel_.active_flag = false;
        sel_.anchor = pos;
        sel_.active = pos;
    }
    cursor_ = pos;
    sync_typing_attr_to_cursor();
}

void Editor::sync_typing_attr_to_cursor() {
    const auto& p = doc_.paragraph(cursor_.line);
    if (cursor_.col > 0 && cursor_.col <= p.chars.size()) {
        typing_attr_ = p.chars[cursor_.col - 1].attr;
    } else if (!p.chars.empty() && cursor_.col < p.chars.size()) {
        typing_attr_ = p.chars[cursor_.col].attr;
    }
}

void Editor::delete_selection_if_any() {
    if (!sel_.empty()) {
        DocPos s = sel_.start();
        DocPos e = sel_.end();
        doc_.erase_range(s, e);
        cursor_ = doc_.clamp(s);
        clear_selection();
    }
}

void Editor::toggle_attr(CharAttr flag) {
    if (!sel_.empty()) {
        push_undo();
        doc_.toggle_attr_range(sel_.start(), sel_.end(), flag);
    } else {
        typing_attr_ ^= flag;
    }
}

void Editor::clear_attrs() {
    if (!sel_.empty()) {
        push_undo();
        doc_.apply_attr_range(sel_.start(), sel_.end(),
                              CharAttr::Bold | CharAttr::Italic | CharAttr::Underline |
                              CharAttr::Strike | CharAttr::SmallCaps,
                              false);
    }
    typing_attr_ = CharAttr::None;
}

void Editor::set_alignment(Alignment align) {
    push_undo();
    std::size_t l0 = sel_.empty() ? cursor_.line : sel_.start().line;
    std::size_t l1 = sel_.empty() ? cursor_.line : sel_.end().line;
    for (std::size_t ln = l0; ln <= l1; ++ln) {
        doc_.paragraph(ln).align = align;
    }
    doc_.set_dirty(true);
}

void Editor::toggle_double_spacing() {
    push_undo();
    std::size_t l0 = sel_.empty() ? cursor_.line : sel_.start().line;
    std::size_t l1 = sel_.empty() ? cursor_.line : sel_.end().line;
    bool all_double = true;
    for (std::size_t ln = l0; ln <= l1; ++ln) {
        if (!doc_.paragraph(ln).double_spaced) {
            all_double = false;
            break;
        }
    }
    bool next = !all_double;
    for (std::size_t ln = l0; ln <= l1; ++ln) {
        doc_.paragraph(ln).double_spaced = next;
    }
    doc_.set_dirty(true);
    status_message_ = next ? "Double spacing ON." : "Double spacing OFF.";
}

void Editor::toggle_page_break() {
    push_undo();
    auto& p = doc_.paragraph(cursor_.line);
    p.page_break_before = !p.page_break_before;
    doc_.set_dirty(true);
    status_message_ = p.page_break_before ? "Page break inserted." : "Page break removed.";
}

void Editor::insert_char(char ch) {
    push_undo();
    delete_selection_if_any();
    if (overtype_) {
        doc_.overwrite_char(cursor_, ch, typing_attr_);
    } else {
        doc_.insert_char(cursor_, ch, typing_attr_);
    }
    cursor_.col++;
}

void Editor::insert_tab() {
    insert_char('\t');
}

void Editor::insert_newline() {
    push_undo();
    delete_selection_if_any();
    doc_.insert_newline(cursor_);
    cursor_.line++;
    cursor_.col = 0;
}

void Editor::backspace() {
    push_undo();
    if (!sel_.empty()) {
        delete_selection_if_any();
        return;
    }
    if (cursor_.col > 0) {
        doc_.erase_char_before(cursor_);
        cursor_.col--;
    } else if (cursor_.line > 0) {
        std::size_t prev_len = doc_.paragraph(cursor_.line - 1).length();
        doc_.erase_char_before(cursor_);
        cursor_.line--;
        cursor_.col = prev_len;
    }
}

void Editor::delete_char() {
    push_undo();
    if (!sel_.empty()) {
        delete_selection_if_any();
        return;
    }
    doc_.erase_char_at(cursor_);
}

void Editor::delete_line() {
    push_undo();
    std::size_t ln = cursor_.line;
    if (doc_.line_count() == 1) {
        doc_.paragraph(0).chars.clear();
        cursor_ = {0, 0};
    } else {
        auto removed = doc_.extract_range({ln, 0}, {ln, doc_.paragraph(ln).length()});
        scrap_ = std::move(removed);
        doc_.erase_range({ln, 0}, (ln + 1 < doc_.line_count()) ? DocPos{ln + 1, 0} : DocPos{ln, doc_.paragraph(ln).length()});
        if (cursor_.line >= doc_.line_count()) cursor_.line = doc_.line_count() - 1;
        cursor_.col = 0;
    }
    doc_.set_dirty(true);
    clear_selection();
    status_message_ = "Deleted line to scrap.";
}

void Editor::move_left(bool extend) {
    DocPos next = cursor_;
    if (next.col > 0) {
        next.col--;
    } else if (next.line > 0) {
        next.line--;
        next.col = doc_.paragraph(next.line).length();
    }
    set_cursor(next, extend);
}

void Editor::move_right(bool extend) {
    DocPos next = cursor_;
    if (next.col < doc_.paragraph(next.line).length()) {
        next.col++;
    } else if (next.line + 1 < doc_.line_count()) {
        next.line++;
        next.col = 0;
    }
    set_cursor(next, extend);
}

void Editor::move_up(bool extend) {
    DocPos next = cursor_;
    if (next.line > 0) {
        next.line--;
        next.col = std::min(next.col, doc_.paragraph(next.line).length());
    } else {
        next.col = 0;
    }
    set_cursor(next, extend);
}

void Editor::move_down(bool extend) {
    DocPos next = cursor_;
    if (next.line + 1 < doc_.line_count()) {
        next.line++;
        next.col = std::min(next.col, doc_.paragraph(next.line).length());
    } else {
        next.col = doc_.paragraph(next.line).length();
    }
    set_cursor(next, extend);
}

void Editor::move_home(bool extend) {
    set_cursor({cursor_.line, 0}, extend);
}

void Editor::move_end(bool extend) {
    set_cursor({cursor_.line, doc_.paragraph(cursor_.line).length()}, extend);
}

void Editor::move_page_up(int page_rows, bool extend) {
    std::size_t jump = static_cast<std::size_t>(std::max(1, page_rows - 1));
    DocPos next = cursor_;
    next.line = (next.line > jump) ? (next.line - jump) : 0;
    next.col = std::min(next.col, doc_.paragraph(next.line).length());
    set_cursor(next, extend);
}

void Editor::move_page_down(int page_rows, bool extend) {
    std::size_t jump = static_cast<std::size_t>(std::max(1, page_rows - 1));
    DocPos next = cursor_;
    next.line = std::min(doc_.line_count() - 1, next.line + jump);
    next.col = std::min(next.col, doc_.paragraph(next.line).length());
    set_cursor(next, extend);
}

void Editor::goto_line(std::size_t one_based_line) {
    if (one_based_line == 0) one_based_line = 1;
    std::size_t ln = std::min(doc_.line_count() - 1, one_based_line - 1);
    set_cursor({ln, 0}, false);
    status_message_ = "Moved to line " + std::to_string(ln + 1) + ".";
}

void Editor::copy_to_scrap() {
    if (sel_.empty()) {
        status_message_ = "Nothing selected to copy.";
        return;
    }
    scrap_ = doc_.extract_range(sel_.start(), sel_.end());
    status_message_ = "Copied selection to scrap.";
}

void Editor::cut_to_scrap() {
    if (sel_.empty()) {
        status_message_ = "Nothing selected to cut.";
        return;
    }
    push_undo();
    scrap_ = doc_.extract_range(sel_.start(), sel_.end());
    delete_selection_if_any();
    status_message_ = "Cut selection to scrap.";
}

void Editor::paste_from_scrap() {
    if (scrap_.empty()) {
        status_message_ = "Scrap is empty.";
        return;
    }
    push_undo();
    delete_selection_if_any();
    DocPos start = cursor_;
    doc_.insert_fragment(start, scrap_);
    if (scrap_.size() == 1) {
        cursor_.col += scrap_[0].chars.size();
    } else {
        cursor_.line += scrap_.size() - 1;
        cursor_.col = scrap_.back().chars.size();
    }
    cursor_ = doc_.clamp(cursor_);
    status_message_ = "Inserted from scrap.";
}

bool Editor::find_next() {
    if (last_search_.empty()) {
        status_message_ = "No previous search text.";
        return false;
    }
    DocPos from = cursor_;
    if (!sel_.empty() && sel_.end().line == cursor_.line) {
        from = sel_.end();
    } else if (from.col < doc_.paragraph(from.line).length()) {
        from.col++;
    } else if (from.line + 1 < doc_.line_count()) {
        from.line++;
        from.col = 0;
    } else {
        from = {0, 0};
    }

    DocPos ms, me;
    if (doc_.find_next(last_search_, from, last_case_sensitive_, ms, me)) {
        sel_.active_flag = true;
        sel_.anchor = ms;
        sel_.active = me;
        cursor_ = me;
        status_message_ = "Found \"" + last_search_ + "\" at line " + std::to_string(ms.line + 1) + ".";
        return true;
    }
    status_message_ = "Not found: \"" + last_search_ + "\".";
    return false;
}

std::vector<VisualRow> Editor::build_visual_rows(int wrap_width) const {
    std::vector<VisualRow> rows;
    int width = std::max(10, wrap_width);
    int tab_w = doc_.tab_width();

    for (std::size_t ln = 0; ln < doc_.line_count(); ++ln) {
        const auto& p = doc_.paragraph(ln);
        if (p.chars.empty()) {
            rows.push_back(VisualRow{ln, 0, 0, 0, p.align, p.page_break_before, false});
            if (p.double_spaced) {
                rows.push_back(VisualRow{ln, 0, 0, 0, p.align, false, true});
            }
            continue;
        }
        std::size_t start = 0;
        bool first_row = true;
        while (start < p.chars.size()) {
            std::size_t col = start;
            int vis_w = 0;
            std::size_t last_space = start;
            bool saw_space = false;

            while (col < p.chars.size()) {
                int step = (p.chars[col].ch == '\t') ? (tab_w - (vis_w % tab_w)) : 1;
                if (vis_w + step > width && col > start) {
                    break;
                }
                if (p.chars[col].ch == ' ') {
                    last_space = col;
                    saw_space = true;
                }
                vis_w += step;
                col++;
            }

            std::size_t end = col;
            if (col < p.chars.size() && saw_space && last_space > start) {
                end = last_space + 1;
                // Recompute display width cleanly.
                vis_w = 0;
                for (std::size_t k = start; k < end; ++k) {
                    vis_w += (p.chars[k].ch == '\t') ? (tab_w - (vis_w % tab_w)) : 1;
                }
            }
            rows.push_back(VisualRow{ln, start, end, static_cast<std::size_t>(vis_w),
                                     p.align, first_row && p.page_break_before, false});
            if (p.double_spaced) {
                rows.push_back(VisualRow{ln, end, end, 0, p.align, false, true});
            }
            start = end;
            first_row = false;
        }
    }
    if (rows.empty()) {
        rows.push_back(VisualRow{0, 0, 0, 0, Alignment::Left, false, false});
    }
    return rows;
}

std::size_t Editor::cursor_visual_row(const std::vector<VisualRow>& rows, int& out_visual_col) const {
    int tab_w = doc_.tab_width();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& r = rows[i];
        if (r.para_index != cursor_.line || r.is_spacing_blank) continue;
        bool is_last_for_para = true;
        for (std::size_t j = i + 1; j < rows.size(); ++j) {
            if (rows[j].para_index != r.para_index) break;
            if (!rows[j].is_spacing_blank) {
                is_last_for_para = false;
                break;
            }
        }
        if ((cursor_.col >= r.start_col && cursor_.col < r.end_col) ||
            (is_last_for_para && cursor_.col >= r.start_col)) {
            const auto& chars = doc_.paragraph(r.para_index).chars;
            int vcol = 0;
            for (std::size_t c = r.start_col; c < cursor_.col && c < chars.size(); ++c) {
                vcol += (chars[c].ch == '\t') ? (tab_w - (vcol % tab_w)) : 1;
            }
            out_visual_col = vcol;
            return i;
        }
    }
    out_visual_col = 0;
    return 0;
}

void Editor::ensure_cursor_visible(int viewport_rows, int wrap_width) {
    if (viewport_rows <= 0) return;
    auto rows = build_visual_rows(wrap_width);
    int vcol = 0;
    std::size_t cur_row = cursor_visual_row(rows, vcol);
    if (cur_row < scroll_row_) {
        scroll_row_ = cur_row;
    } else if (cur_row >= scroll_row_ + static_cast<std::size_t>(viewport_rows)) {
        scroll_row_ = cur_row - static_cast<std::size_t>(viewport_rows) + 1;
    }
    if (scroll_row_ >= rows.size()) {
        scroll_row_ = rows.empty() ? 0 : rows.size() - 1;
    }
}

} // namespace dosword
