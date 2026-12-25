#include "dosword/document.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace dosword {

namespace {

constexpr const char* kDwdMagic = "%%DOSWORD1%%";

char align_to_char(Alignment a) {
    switch (a) {
        case Alignment::Left: return 'L';
        case Alignment::Center: return 'C';
        case Alignment::Right: return 'R';
        case Alignment::Justify: return 'J';
    }
    return 'L';
}

Alignment char_to_align(char c) {
    switch (c) {
        case 'C': return Alignment::Center;
        case 'R': return Alignment::Right;
        case 'J': return Alignment::Justify;
        default: return Alignment::Left;
    }
}

std::string escape_text(char ch) {
    if (ch == '\\') return "\\\\";
    if (ch == '\t') return "\\t";
    return std::string(1, ch);
}

std::string format_attr_hex(CharAttr attr) {
    static constexpr const char* kHex = "0123456789ABCDEF";
    uint8_t v = static_cast<uint8_t>(attr);
    std::string s;
    s.push_back(kHex[(v >> 4) & 0xF]);
    s.push_back(kHex[v & 0xF]);
    return s;
}

uint8_t parse_hex_byte(const std::string& s, std::size_t pos) {
    auto val = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
        if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(10 + c - 'A');
        if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(10 + c - 'a');
        return 0;
    };
    if (pos + 1 >= s.size()) return 0;
    return static_cast<uint8_t>((val(s[pos]) << 4) | val(s[pos + 1]));
}

bool ends_with(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

} // namespace

std::string Paragraph::plain_text() const {
    std::string out;
    out.reserve(chars.size());
    for (const auto& sc : chars) out.push_back(sc.ch);
    return out;
}

Document::Document() {
    clear();
}

void Document::clear() {
    paragraphs_.clear();
    paragraphs_.emplace_back();
    filepath_.clear();
    dirty_ = false;
    left_margin_ = 0;
    right_margin_ = 70;
    tab_width_ = 4;
    lines_per_page_ = 55;
}

std::string Document::filename() const {
    if (filepath_.empty()) return "UNTITLED.DOC";
    auto slash = filepath_.find_last_of("/\\");
    if (slash == std::string::npos) return filepath_;
    return filepath_.substr(slash + 1);
}

bool Document::is_dwd_header(const std::string& data) {
    return data.rfind(kDwdMagic, 0) == 0;
}

char Document::to_lower_ascii(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

bool Document::load_from_file(const std::string& path, std::string& error_out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error_out = "Cannot open file: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    std::string data = ss.str();

    if (is_dwd_header(data)) {
        deserialize_dwd(data);
    } else {
        from_plain_text(data);
    }
    filepath_ = path;
    dirty_ = false;
    return true;
}

bool Document::save_to_file(const std::string& path, std::string& error_out) const {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error_out = "Cannot write file: " + path;
        return false;
    }
    if (ends_with(path, ".dwd") || ends_with(path, ".DWD")) {
        out << serialize_dwd();
    } else {
        out << to_plain_text();
    }
    if (!out.good()) {
        error_out = "Error writing file: " + path;
        return false;
    }
    return true;
}

std::string Document::serialize_dwd() const {
    std::ostringstream out;
    out << kDwdMagic << "\n";
    out << "@M " << left_margin_ << " " << right_margin_ << " " << tab_width_ << " " << lines_per_page_ << "\n";
    for (const auto& p : paragraphs_) {
        if (p.double_spaced) {
            out << "@S 2\n";
        }
        out << "@P " << align_to_char(p.align) << " " << (p.page_break_before ? 1 : 0) << " ";
        CharAttr cur = CharAttr::None;
        for (const auto& sc : p.chars) {
            if (sc.attr != cur) {
                cur = sc.attr;
                out << "\\a" << format_attr_hex(cur);
            }
            out << escape_text(sc.ch);
        }
        out << "\n";
    }
    return out.str();
}

void Document::deserialize_dwd(const std::string& data) {
    paragraphs_.clear();
    left_margin_ = 0;
    right_margin_ = 70;
    tab_width_ = 4;
    lines_per_page_ = 55;

    std::istringstream in(data);
    std::string line;
    bool first = true;
    bool pending_double_spaced = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) {
            first = false;
            continue;
        }
        if (line.rfind("@M ", 0) == 0) {
            std::istringstream ms(line.substr(3));
            int l = 0, r = 70, t = 4, lpp = 55;
            if (ms >> l >> r >> t >> lpp) {
                set_margins(l, r);
                set_tab_width(t);
                set_lines_per_page(lpp);
            }
        } else if (line == "@S 2") {
            pending_double_spaced = true;
        } else if (line.rfind("@P ", 0) == 0 && line.size() >= 7) {
            Paragraph p;
            p.align = char_to_align(line[3]);
            p.page_break_before = (line[5] == '1');
            p.double_spaced = pending_double_spaced;
            pending_double_spaced = false;
            CharAttr cur = CharAttr::None;
            for (std::size_t i = 7; i < line.size(); ++i) {
                if (line[i] == '\\' && i + 1 < line.size()) {
                    char next = line[i + 1];
                    if (next == '\\') {
                        p.chars.push_back({'\\', cur});
                        ++i;
                    } else if (next == 't') {
                        p.chars.push_back({'\t', cur});
                        ++i;
                    } else if (next == 'a' && i + 3 < line.size()) {
                        cur = static_cast<CharAttr>(parse_hex_byte(line, i + 2));
                        i += 3;
                    } else {
                        p.chars.push_back({line[i], cur});
                    }
                } else {
                    p.chars.push_back({line[i], cur});
                }
            }
            paragraphs_.push_back(std::move(p));
        }
    }
    if (paragraphs_.empty()) {
        paragraphs_.emplace_back();
    }
    dirty_ = false;
}

std::string Document::to_plain_text() const {
    std::string out;
    for (std::size_t i = 0; i < paragraphs_.size(); ++i) {
        if (paragraphs_[i].page_break_before && i > 0) {
            out.push_back('\f');
            out.push_back('\n');
        }
        out += paragraphs_[i].plain_text();
        if (i + 1 < paragraphs_.size()) {
            out.push_back('\n');
        }
    }
    return out;
}

void Document::from_plain_text(const std::string& text) {
    paragraphs_.clear();
    Paragraph cur;
    bool pending_page_break = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c == '\r') {
            continue;
        }
        if (c == '\f') {
            if (!cur.empty()) {
                paragraphs_.push_back(std::move(cur));
                cur = Paragraph{};
            }
            pending_page_break = true;
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
            continue;
        }
        if (c == '\n') {
            paragraphs_.push_back(std::move(cur));
            cur = Paragraph{};
            cur.page_break_before = pending_page_break;
            pending_page_break = false;
            continue;
        }
        if (c == '\t' || static_cast<unsigned char>(c) >= 32) {
            cur.chars.push_back({c, CharAttr::None});
        }
    }
    if (pending_page_break) cur.page_break_before = true;
    paragraphs_.push_back(std::move(cur));
    if (paragraphs_.empty()) paragraphs_.emplace_back();
    dirty_ = false;
}

DocPos Document::clamp(DocPos pos) const {
    if (paragraphs_.empty()) return {0, 0};
    if (pos.line >= paragraphs_.size()) {
        pos.line = paragraphs_.size() - 1;
    }
    if (pos.col > paragraphs_[pos.line].chars.size()) {
        pos.col = paragraphs_[pos.line].chars.size();
    }
    return pos;
}

void Document::insert_char(DocPos pos, char ch, CharAttr attr) {
    pos = clamp(pos);
    auto& chars = paragraphs_[pos.line].chars;
    chars.insert(chars.begin() + static_cast<std::ptrdiff_t>(pos.col), StyledChar{ch, attr});
    dirty_ = true;
}

void Document::overwrite_char(DocPos pos, char ch, CharAttr attr) {
    pos = clamp(pos);
    auto& chars = paragraphs_[pos.line].chars;
    if (pos.col < chars.size()) {
        chars[pos.col] = StyledChar{ch, attr};
    } else {
        chars.push_back(StyledChar{ch, attr});
    }
    dirty_ = true;
}

void Document::insert_newline(DocPos pos) {
    pos = clamp(pos);
    Paragraph& cur = paragraphs_[pos.line];
    Paragraph next;
    next.align = cur.align;
    next.double_spaced = cur.double_spaced;
    next.chars.assign(cur.chars.begin() + static_cast<std::ptrdiff_t>(pos.col), cur.chars.end());
    cur.chars.erase(cur.chars.begin() + static_cast<std::ptrdiff_t>(pos.col), cur.chars.end());
    paragraphs_.insert(paragraphs_.begin() + static_cast<std::ptrdiff_t>(pos.line + 1), std::move(next));
    dirty_ = true;
}

void Document::erase_char_before(DocPos pos) {
    pos = clamp(pos);
    if (pos.col > 0) {
        auto& chars = paragraphs_[pos.line].chars;
        chars.erase(chars.begin() + static_cast<std::ptrdiff_t>(pos.col - 1));
        dirty_ = true;
    } else if (pos.line > 0) {
        auto& prev = paragraphs_[pos.line - 1].chars;
        auto& cur = paragraphs_[pos.line].chars;
        prev.insert(prev.end(), cur.begin(), cur.end());
        paragraphs_.erase(paragraphs_.begin() + static_cast<std::ptrdiff_t>(pos.line));
        dirty_ = true;
    }
}

void Document::erase_char_at(DocPos pos) {
    pos = clamp(pos);
    auto& cur = paragraphs_[pos.line].chars;
    if (pos.col < cur.size()) {
        cur.erase(cur.begin() + static_cast<std::ptrdiff_t>(pos.col));
        dirty_ = true;
    } else if (pos.line + 1 < paragraphs_.size()) {
        auto& next = paragraphs_[pos.line + 1].chars;
        cur.insert(cur.end(), next.begin(), next.end());
        paragraphs_.erase(paragraphs_.begin() + static_cast<std::ptrdiff_t>(pos.line + 1));
        dirty_ = true;
    }
}

void Document::erase_range(DocPos start, DocPos end) {
    start = clamp(start);
    end = clamp(end);
    if (end < start) std::swap(start, end);
    if (start == end) return;

    if (start.line == end.line) {
        auto& chars = paragraphs_[start.line].chars;
        chars.erase(chars.begin() + static_cast<std::ptrdiff_t>(start.col),
                    chars.begin() + static_cast<std::ptrdiff_t>(end.col));
    } else {
        auto& first = paragraphs_[start.line].chars;
        auto& last = paragraphs_[end.line].chars;
        first.erase(first.begin() + static_cast<std::ptrdiff_t>(start.col), first.end());
        first.insert(first.end(), last.begin() + static_cast<std::ptrdiff_t>(end.col), last.end());
        paragraphs_.erase(paragraphs_.begin() + static_cast<std::ptrdiff_t>(start.line + 1),
                          paragraphs_.begin() + static_cast<std::ptrdiff_t>(end.line + 1));
    }
    dirty_ = true;
}

std::vector<Paragraph> Document::extract_range(DocPos start, DocPos end) const {
    start = clamp(start);
    end = clamp(end);
    if (end < start) std::swap(start, end);
    std::vector<Paragraph> out;
    if (start == end) return out;

    if (start.line == end.line) {
        Paragraph p;
        p.align = paragraphs_[start.line].align;
        p.double_spaced = paragraphs_[start.line].double_spaced;
        const auto& chars = paragraphs_[start.line].chars;
        p.chars.assign(chars.begin() + static_cast<std::ptrdiff_t>(start.col),
                       chars.begin() + static_cast<std::ptrdiff_t>(end.col));
        out.push_back(std::move(p));
        return out;
    }

    for (std::size_t ln = start.line; ln <= end.line; ++ln) {
        Paragraph p;
        p.align = paragraphs_[ln].align;
        p.double_spaced = paragraphs_[ln].double_spaced;
        const auto& chars = paragraphs_[ln].chars;
        if (ln == start.line) {
            p.chars.assign(chars.begin() + static_cast<std::ptrdiff_t>(start.col), chars.end());
        } else if (ln == end.line) {
            p.chars.assign(chars.begin(), chars.begin() + static_cast<std::ptrdiff_t>(end.col));
        } else {
            p.chars = chars;
        }
        out.push_back(std::move(p));
    }
    return out;
}

void Document::insert_fragment(DocPos pos, const std::vector<Paragraph>& fragment) {
    if (fragment.empty()) return;
    pos = clamp(pos);

    if (fragment.size() == 1) {
        auto& dst = paragraphs_[pos.line].chars;
        dst.insert(dst.begin() + static_cast<std::ptrdiff_t>(pos.col),
                   fragment[0].chars.begin(), fragment[0].chars.end());
        dirty_ = true;
        return;
    }

    std::vector<StyledChar> tail(
        paragraphs_[pos.line].chars.begin() + static_cast<std::ptrdiff_t>(pos.col),
        paragraphs_[pos.line].chars.end());
    paragraphs_[pos.line].chars.erase(
        paragraphs_[pos.line].chars.begin() + static_cast<std::ptrdiff_t>(pos.col),
        paragraphs_[pos.line].chars.end());

    paragraphs_[pos.line].chars.insert(
        paragraphs_[pos.line].chars.end(),
        fragment.front().chars.begin(), fragment.front().chars.end());

    std::size_t insert_at = pos.line + 1;
    for (std::size_t i = 1; i + 1 < fragment.size(); ++i) {
        paragraphs_.insert(paragraphs_.begin() + static_cast<std::ptrdiff_t>(insert_at), fragment[i]);
        ++insert_at;
    }

    Paragraph last_p = fragment.back();
    last_p.chars.insert(last_p.chars.end(), tail.begin(), tail.end());
    paragraphs_.insert(paragraphs_.begin() + static_cast<std::ptrdiff_t>(insert_at), std::move(last_p));
    dirty_ = true;
}

void Document::apply_attr_range(DocPos start, DocPos end, CharAttr flag, bool set) {
    start = clamp(start);
    end = clamp(end);
    if (end < start) std::swap(start, end);
    if (start == end) return;

    for (std::size_t ln = start.line; ln <= end.line; ++ln) {
        std::size_t c0 = (ln == start.line) ? start.col : 0;
        std::size_t c1 = (ln == end.line) ? end.col : paragraphs_[ln].chars.size();
        for (std::size_t c = c0; c < c1; ++c) {
            if (set) {
                paragraphs_[ln].chars[c].attr |= flag;
            } else {
                paragraphs_[ln].chars[c].attr = paragraphs_[ln].chars[c].attr & (~flag);
            }
        }
    }
    dirty_ = true;
}

void Document::toggle_attr_range(DocPos start, DocPos end, CharAttr flag) {
    start = clamp(start);
    end = clamp(end);
    if (end < start) std::swap(start, end);
    if (start == end) return;

    bool all_set = true;
    for (std::size_t ln = start.line; ln <= end.line && all_set; ++ln) {
        std::size_t c0 = (ln == start.line) ? start.col : 0;
        std::size_t c1 = (ln == end.line) ? end.col : paragraphs_[ln].chars.size();
        for (std::size_t c = c0; c < c1; ++c) {
            if (!has_attr(paragraphs_[ln].chars[c].attr, flag)) {
                all_set = false;
                break;
            }
        }
    }
    apply_attr_range(start, end, flag, !all_set);
}

bool Document::find_next(const std::string& query, DocPos from, bool case_sensitive,
                         DocPos& match_start, DocPos& match_end) const {
    if (query.empty()) return false;
    from = clamp(from);

    std::string needle = query;
    if (!case_sensitive) {
        for (char& c : needle) c = to_lower_ascii(c);
    }

    auto search_from = [&](std::size_t start_line, std::size_t start_col,
                           std::size_t end_line) -> bool {
        for (std::size_t ln = start_line; ln <= end_line && ln < paragraphs_.size(); ++ln) {
            std::string hay = paragraphs_[ln].plain_text();
            if (!case_sensitive) {
                for (char& c : hay) c = to_lower_ascii(c);
            }
            std::size_t begin_col = (ln == start_line) ? start_col : 0;
            if (begin_col > hay.size()) continue;
            auto pos = hay.find(needle, begin_col);
            if (pos != std::string::npos) {
                match_start = {ln, pos};
                match_end = {ln, pos + needle.size()};
                return true;
            }
        }
        return false;
    };

    if (search_from(from.line, from.col, paragraphs_.size() - 1)) return true;
    // Wrap around to top
    return search_from(0, 0, from.line);
}

std::size_t Document::replace_all(const std::string& query, const std::string& replacement, bool case_sensitive) {
    if (query.empty()) return 0;
    std::string needle = query;
    if (!case_sensitive) {
        for (char& c : needle) c = to_lower_ascii(c);
    }

    std::size_t count = 0;
    for (auto& p : paragraphs_) {
        std::string hay = p.plain_text();
        if (!case_sensitive) {
            for (char& c : hay) c = to_lower_ascii(c);
        }
        std::size_t pos = 0;
        while ((pos = hay.find(needle, pos)) != std::string::npos) {
            CharAttr inherit = (pos < p.chars.size()) ? p.chars[pos].attr : CharAttr::None;
            p.chars.erase(p.chars.begin() + static_cast<std::ptrdiff_t>(pos),
                          p.chars.begin() + static_cast<std::ptrdiff_t>(pos + needle.size()));
            for (std::size_t k = 0; k < replacement.size(); ++k) {
                p.chars.insert(p.chars.begin() + static_cast<std::ptrdiff_t>(pos + k),
                               StyledChar{replacement[k], inherit});
            }
            std::string rep_cmp = replacement;
            if (!case_sensitive) {
                for (char& c : rep_cmp) c = to_lower_ascii(c);
            }
            hay.replace(pos, needle.size(), rep_cmp);
            pos += replacement.size();
            ++count;
        }
    }
    if (count > 0) dirty_ = true;
    return count;
}

DocumentStats Document::stats() const {
    DocumentStats st;
    st.lines = paragraphs_.size();
    std::size_t effective_lines = 0;
    for (std::size_t i = 0; i < paragraphs_.size(); ++i) {
        const auto& p = paragraphs_[i];
        if (p.page_break_before && i > 0) {
            st.pages++;
            effective_lines = 0;
        }
        std::size_t line_cost = p.double_spaced ? 2 : 1;
        effective_lines += line_cost;
        if (effective_lines > static_cast<std::size_t>(lines_per_page_)) {
            st.pages++;
            effective_lines = line_cost;
        }
        st.chars += p.chars.size();
        bool in_word = false;
        for (const auto& sc : p.chars) {
            if (!std::isspace(static_cast<unsigned char>(sc.ch))) {
                if (!in_word) {
                    in_word = true;
                    st.words++;
                }
            } else {
                in_word = false;
            }
        }
    }
    return st;
}

void Document::set_margins(int left, int right) {
    left_margin_ = std::clamp(left, 0, 40);
    right_margin_ = std::clamp(right, left_margin_ + 20, 120);
    dirty_ = true;
}

void Document::set_tab_width(int tw) {
    tab_width_ = std::clamp(tw, 2, 16);
}

void Document::set_lines_per_page(int lpp) {
    lines_per_page_ = std::clamp(lpp, 10, 120);
}

void Document::set_paragraphs(std::vector<Paragraph> p) {
    paragraphs_ = std::move(p);
    if (paragraphs_.empty()) paragraphs_.emplace_back();
    dirty_ = true;
}

} // namespace dosword
