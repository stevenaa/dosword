#pragma once

#include "dosword/types.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace dosword {

struct Paragraph {
    std::vector<StyledChar> chars;
    Alignment align = Alignment::Left;
    bool page_break_before = false;
    bool double_spaced = false;

    std::size_t length() const { return chars.size(); }
    bool empty() const { return chars.empty(); }
    std::string plain_text() const;
};

struct DocumentStats {
    std::size_t lines = 0;
    std::size_t words = 0;
    std::size_t chars = 0;
    std::size_t pages = 1;
};

class Document {
public:
    Document();

    void clear();
    bool load_from_file(const std::string& path, std::string& error_out);
    bool save_to_file(const std::string& path, std::string& error_out) const;

    std::string serialize_dwd() const;
    void deserialize_dwd(const std::string& data);

    std::string to_plain_text() const;
    void from_plain_text(const std::string& text);

    std::size_t line_count() const { return paragraphs_.size(); }
    const Paragraph& paragraph(std::size_t index) const { return paragraphs_[index]; }
    Paragraph& paragraph(std::size_t index) { return paragraphs_[index]; }

    void insert_char(DocPos pos, char ch, CharAttr attr);
    void overwrite_char(DocPos pos, char ch, CharAttr attr);
    void insert_newline(DocPos pos);
    void erase_char_before(DocPos pos);
    void erase_char_at(DocPos pos);
    void erase_range(DocPos start, DocPos end);
    void insert_fragment(DocPos pos, const std::vector<Paragraph>& fragment);
    std::vector<Paragraph> extract_range(DocPos start, DocPos end) const;
    void apply_attr_range(DocPos start, DocPos end, CharAttr flag, bool set);
    void toggle_attr_range(DocPos start, DocPos end, CharAttr flag);

    bool find_next(const std::string& query, DocPos from, bool case_sensitive, DocPos& match_start, DocPos& match_end) const;
    std::size_t replace_all(const std::string& query, const std::string& replacement, bool case_sensitive);

    DocumentStats stats() const;

    const std::string& filepath() const { return filepath_; }
    void set_filepath(const std::string& p) { filepath_ = p; }
    std::string filename() const;

    bool dirty() const { return dirty_; }
    void set_dirty(bool d) { dirty_ = d; }

    int left_margin() const { return left_margin_; }
    int right_margin() const { return right_margin_; }
    int tab_width() const { return tab_width_; }
    int lines_per_page() const { return lines_per_page_; }
    void set_margins(int left, int right);
    void set_tab_width(int tw);
    void set_lines_per_page(int lpp);

    const std::vector<Paragraph>& paragraphs() const { return paragraphs_; }
    void set_paragraphs(std::vector<Paragraph> p);

    DocPos clamp(DocPos pos) const;

private:
    static bool is_dwd_header(const std::string& data);
    static char to_lower_ascii(char c);

    std::vector<Paragraph> paragraphs_;
    std::string filepath_;
    bool dirty_ = false;
    int left_margin_ = 0;
    int right_margin_ = 70;
    int tab_width_ = 4;
    int lines_per_page_ = 55;
};

} // namespace dosword
