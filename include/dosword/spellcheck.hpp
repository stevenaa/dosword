#pragma once

#include "dosword/document.hpp"
#include "dosword/types.hpp"

#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

namespace dosword {

struct SpellIssue {
    DocPos start;
    DocPos end;
    std::string word;
};

class SpellChecker {
public:
    SpellChecker() = default;

    bool load_system_dictionary();
    bool load_dictionary_file(const std::string& path);
    bool load_user_dictionary(const std::string& path);
    bool add_word(const std::string& word, const std::string& user_dict_path = "");
    void ignore_word(const std::string& word);
    void clear_ignored();

    bool is_loaded() const { return loaded_; }
    std::size_t dictionary_size() const { return dict_.size() + user_words_.size(); }

    bool is_correct(const std::string& word) const;
    bool find_next_issue(const Document& doc, DocPos from, SpellIssue& out) const;
    std::vector<SpellIssue> find_all_issues(const Document& doc) const;
    std::vector<std::string> suggest(const std::string& word, std::size_t max_suggestions = 5) const;

    static std::string default_user_dict_path();

private:
    static std::string to_lower_ascii(const std::string& s);
    static bool is_word_char(char c);
    static bool should_skip_token(const std::string& token);

    std::unordered_set<std::string> dict_;
    std::unordered_set<std::string> user_words_;
    std::unordered_set<std::string> ignored_words_;
    bool loaded_ = false;
};

} // namespace dosword
