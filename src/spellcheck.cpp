#include "dosword/spellcheck.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace dosword {

std::string SpellChecker::to_lower_ascii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

bool SpellChecker::is_word_char(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '\'';
}

bool SpellChecker::should_skip_token(const std::string& token) {
    if (token.size() <= 1) return true;
    bool all_upper = true;
    for (char c : token) {
        if (std::isdigit(static_cast<unsigned char>(c))) return true;
        if (std::isalpha(static_cast<unsigned char>(c)) && !std::isupper(static_cast<unsigned char>(c))) {
            all_upper = false;
        }
    }
    // Skip short all-caps acronyms like DOS, CPU, CRT, ESC.
    if (all_upper && token.size() <= 4) return true;
    return false;
}

std::string SpellChecker::default_user_dict_path() {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    if (xdg && xdg[0] != '\0') {
        return std::string(xdg) + "/dosword/user_dict.txt";
    }
    const char* home = std::getenv("HOME");
    if (home && home[0] != '\0') {
        return std::string(home) + "/.config/dosword/user_dict.txt";
    }
    return "";
}

bool SpellChecker::load_system_dictionary() {
    if (loaded_) return !dict_.empty();
    static constexpr const char* kPaths[] = {
        "/usr/share/dict/words",
        "/usr/share/dict/american-english",
        "/usr/share/dict/british-english",
    };
    for (const char* path : kPaths) {
        if (load_dictionary_file(path)) {
            return true;
        }
    }
    loaded_ = true;
    return false;
}

bool SpellChecker::load_dictionary_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        dict_.insert(to_lower_ascii(line));
    }
    loaded_ = true;
    return !dict_.empty();
}

bool SpellChecker::load_user_dictionary(const std::string& path) {
    if (path.empty()) return false;
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        user_words_.insert(to_lower_ascii(line));
    }
    return true;
}

bool SpellChecker::add_word(const std::string& word, const std::string& user_dict_path) {
    if (word.empty()) return false;
    std::string lower = to_lower_ascii(word);
    user_words_.insert(lower);
    if (user_dict_path.empty()) return true;

    std::error_code ec;
    std::filesystem::path fs_path(user_dict_path);
    if (fs_path.has_parent_path()) {
        std::filesystem::create_directories(fs_path.parent_path(), ec);
        if (ec) return false;
    }
    std::ofstream out(user_dict_path, std::ios::app);
    if (!out) return false;
    out << lower << "\n";
    return out.good();
}

void SpellChecker::ignore_word(const std::string& word) {
    if (!word.empty()) {
        ignored_words_.insert(to_lower_ascii(word));
    }
}

void SpellChecker::clear_ignored() {
    ignored_words_.clear();
}

bool SpellChecker::is_correct(const std::string& word) const {
    if (should_skip_token(word)) return true;
    std::string lower = to_lower_ascii(word);
    if (ignored_words_.count(lower)) return true;
    if (user_words_.count(lower)) return true;
    if (dict_.count(lower)) return true;
    // Handle possessive 's
    if (lower.size() > 2 && lower.compare(lower.size() - 2, 2, "'s") == 0) {
        std::string stem = lower.substr(0, lower.size() - 2);
        if (dict_.count(stem) || user_words_.count(stem)) return true;
    }
    return false;
}

bool SpellChecker::find_next_issue(const Document& doc, DocPos from, SpellIssue& out) const {
    if (doc.line_count() == 0) return false;
    from = doc.clamp(from);

    auto scan_range = [&](std::size_t start_line, std::size_t start_col,
                          std::size_t end_line) -> bool {
        for (std::size_t ln = start_line; ln <= end_line && ln < doc.line_count(); ++ln) {
            const std::string text = doc.paragraph(ln).plain_text();
            std::size_t i = (ln == start_line) ? start_col : 0;
            while (i < text.size()) {
                while (i < text.size() && !is_word_char(text[i])) ++i;
                if (i >= text.size()) break;
                std::size_t tok_start = i;
                while (i < text.size() && is_word_char(text[i])) ++i;
                std::size_t tok_end = i;

                // Trim leading/trailing apostrophes.
                while (tok_start < tok_end && text[tok_start] == '\'') ++tok_start;
                while (tok_end > tok_start && text[tok_end - 1] == '\'') --tok_end;
                if (tok_start >= tok_end) continue;

                // Skip tokens immediately adjacent to digits (e.g., v2, foo1).
                bool touches_digit = (tok_start > 0 && std::isdigit(static_cast<unsigned char>(text[tok_start - 1]))) ||
                                     (tok_end < text.size() && std::isdigit(static_cast<unsigned char>(text[tok_end])));
                if (touches_digit) continue;

                std::string token = text.substr(tok_start, tok_end - tok_start);
                if (!is_correct(token)) {
                    out.start = {ln, tok_start};
                    out.end = {ln, tok_end};
                    out.word = std::move(token);
                    return true;
                }
            }
        }
        return false;
    };

    if (scan_range(from.line, from.col, doc.line_count() - 1)) return true;
    return scan_range(0, 0, from.line);
}

std::vector<SpellIssue> SpellChecker::find_all_issues(const Document& doc) const {
    std::vector<SpellIssue> issues;
    for (std::size_t ln = 0; ln < doc.line_count(); ++ln) {
        const std::string text = doc.paragraph(ln).plain_text();
        std::size_t i = 0;
        while (i < text.size()) {
            while (i < text.size() && !is_word_char(text[i])) ++i;
            if (i >= text.size()) break;
            std::size_t tok_start = i;
            while (i < text.size() && is_word_char(text[i])) ++i;
            std::size_t tok_end = i;

            while (tok_start < tok_end && text[tok_start] == '\'') ++tok_start;
            while (tok_end > tok_start && text[tok_end - 1] == '\'') --tok_end;
            if (tok_start >= tok_end) continue;

            bool touches_digit = (tok_start > 0 && std::isdigit(static_cast<unsigned char>(text[tok_start - 1]))) ||
                                 (tok_end < text.size() && std::isdigit(static_cast<unsigned char>(text[tok_end])));
            if (touches_digit) continue;

            std::string token = text.substr(tok_start, tok_end - tok_start);
            if (!is_correct(token)) {
                issues.push_back(SpellIssue{{ln, tok_start}, {ln, tok_end}, std::move(token)});
            }
        }
    }
    return issues;
}

std::vector<std::string> SpellChecker::suggest(const std::string& word, std::size_t max_suggestions) const {
    std::vector<std::string> results;
    if (word.empty() || max_suggestions == 0) return results;

    std::string lower = to_lower_ascii(word);
    bool capitalize = std::isupper(static_cast<unsigned char>(word[0])) != 0;
    std::unordered_set<std::string> seen;

    auto try_candidate = [&](const std::string& cand) {
        if (results.size() >= max_suggestions) return;
        if (cand.empty() || cand == lower || seen.count(cand)) return;
        if (dict_.count(cand) || user_words_.count(cand)) {
            seen.insert(cand);
            std::string display = cand;
            if (capitalize && !display.empty()) {
                display[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(display[0])));
            }
            results.push_back(std::move(display));
        }
    };

    // 1. Transpositions (very common typos like "teh" -> "the")
    for (std::size_t i = 0; i + 1 < lower.size() && results.size() < max_suggestions; ++i) {
        if (lower[i] == lower[i + 1]) continue;
        std::string cand = lower;
        std::swap(cand[i], cand[i + 1]);
        try_candidate(cand);
    }

    // 2. Single-character deletions
    for (std::size_t i = 0; i < lower.size() && results.size() < max_suggestions; ++i) {
        std::string cand = lower.substr(0, i) + lower.substr(i + 1);
        try_candidate(cand);
    }

    // 3. Single-character substitutions
    for (std::size_t i = 0; i < lower.size() && results.size() < max_suggestions; ++i) {
        std::string cand = lower;
        for (char c = 'a'; c <= 'z' && results.size() < max_suggestions; ++c) {
            if (c == lower[i]) continue;
            cand[i] = c;
            try_candidate(cand);
        }
    }

    // 4. Single-character insertions
    for (std::size_t i = 0; i <= lower.size() && results.size() < max_suggestions; ++i) {
        for (char c = 'a'; c <= 'z' && results.size() < max_suggestions; ++c) {
            std::string cand = lower.substr(0, i) + c + lower.substr(i);
            try_candidate(cand);
        }
    }

    return results;
}

} // namespace dosword
