#include "dosword/app.hpp"
#include "dosword/document.hpp"
#include "dosword/editor.hpp"
#include "dosword/screen.hpp"
#include "dosword/spellcheck.hpp"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace dosword;

static void test_document_insert_erase_stats() {
    Document doc;
    assert(doc.line_count() == 1);
    doc.insert_char({0, 0}, 'H', CharAttr::Bold);
    doc.insert_char({0, 1}, 'i', CharAttr::Bold);
    doc.insert_newline({0, 2});
    doc.insert_char({1, 0}, 'W', CharAttr::None);
    doc.insert_char({1, 1}, 'o', CharAttr::None);
    doc.insert_char({1, 2}, 'r', CharAttr::None);
    doc.insert_char({1, 3}, 'd', CharAttr::None);

    assert(doc.line_count() == 2);
    assert(doc.paragraph(0).plain_text() == "Hi");
    assert(doc.paragraph(1).plain_text() == "Word");
    assert(has_attr(doc.paragraph(0).chars[0].attr, CharAttr::Bold));
    assert(!has_attr(doc.paragraph(1).chars[0].attr, CharAttr::Bold));

    DocumentStats st = doc.stats();
    assert(st.lines == 2);
    assert(st.words == 2);
    assert(st.chars == 6);
    assert(st.pages == 1);

    doc.erase_range({0, 1}, {1, 2});
    assert(doc.line_count() == 1);
    assert(doc.paragraph(0).plain_text() == "Hrd");
}

static void test_document_dwd_roundtrip() {
    Document doc;
    doc.set_margins(4, 66);
    doc.set_tab_width(8);
    doc.set_lines_per_page(45);
    doc.insert_char({0, 0}, 'A', CharAttr::Bold | CharAttr::Underline);
    doc.insert_char({0, 1}, 'B', CharAttr::Italic);
    doc.paragraph(0).align = Alignment::Center;
    doc.insert_newline({0, 2});
    doc.paragraph(1).page_break_before = true;
    doc.insert_char({1, 0}, '\\', CharAttr::None);
    doc.insert_char({1, 1}, 't', CharAttr::None);

    std::string serialized = doc.serialize_dwd();
    Document loaded;
    loaded.deserialize_dwd(serialized);

    assert(loaded.left_margin() == 4);
    assert(loaded.right_margin() == 66);
    assert(loaded.tab_width() == 8);
    assert(loaded.lines_per_page() == 45);
    assert(loaded.line_count() == 2);
    assert(loaded.paragraph(0).align == Alignment::Center);
    assert(has_attr(loaded.paragraph(0).chars[0].attr, CharAttr::Bold));
    assert(has_attr(loaded.paragraph(0).chars[0].attr, CharAttr::Underline));
    assert(has_attr(loaded.paragraph(0).chars[1].attr, CharAttr::Italic));
    assert(loaded.paragraph(1).page_break_before);
    assert(loaded.paragraph(1).plain_text() == "\\t");
}

static void test_document_search_replace() {
    Document doc;
    doc.from_plain_text("Hello DOS World\nhello word 5.0");

    DocPos ms, me;
    bool found = doc.find_next("world", {0, 0}, false, ms, me);
    assert(found);
    assert(ms.line == 0 && ms.col == 10);
    assert(me.line == 0 && me.col == 15);

    std::size_t replaced = doc.replace_all("hello", "Greetings", false);
    assert(replaced == 2);
    assert(doc.paragraph(0).plain_text() == "Greetings DOS World");
    assert(doc.paragraph(1).plain_text() == "Greetings word 5.0");
}

static void test_editor_selection_scrap_undo() {
    Editor ed;
    for (char c : std::string("DOS Word")) ed.insert_char(c);
    assert(ed.document().paragraph(0).plain_text() == "DOS Word");

    // Select "DOS " using extend mode
    ed.set_cursor({0, 0}, false);
    ed.toggle_extend_mode();
    ed.set_cursor({0, 4}, false);
    assert(!ed.selection().empty());
    ed.toggle_attr(CharAttr::Bold);
    assert(has_attr(ed.document().paragraph(0).chars[0].attr, CharAttr::Bold));

    ed.cut_to_scrap();
    assert(ed.document().paragraph(0).plain_text() == "Word");
    assert(ed.has_scrap());

    ed.set_cursor({0, 4}, false);
    ed.paste_from_scrap();
    assert(ed.document().paragraph(0).plain_text() == "WordDOS ");

    assert(ed.undo());
    assert(ed.document().paragraph(0).plain_text() == "Word");
    assert(ed.undo());
    assert(ed.document().paragraph(0).plain_text() == "DOS Word");
}

static void test_visual_wrap_and_render() {
    App app;
    for (char c : std::string("This is a sample line written inside DOSWord 5.0.")) {
        app.handle_key({KeyCode::Char, c});
    }
    app.handle_key({KeyCode::Escape, 0});
    assert(app.mode() == AppMode::Menu);

    Screen screen(80, 25);
    app.render_frame(screen);
    std::string ansi = screen.render_ansi();
    assert(ansi.find("COMMAND:") != std::string::npos);
    assert(ansi.find("UNTITLED.DOC") != std::string::npos);
    assert(ansi.find("This is a sample") != std::string::npos);
}

static void test_double_spacing() {
    // .dwd roundtrip and backwards compatibility
    Document doc;
    doc.from_plain_text("First\nSecond");
    doc.paragraph(0).double_spaced = true;
    doc.paragraph(1).double_spaced = false;
    std::string serialized = doc.serialize_dwd();
    assert(serialized.find("@S 2\n@P L 0 ") != std::string::npos);

    Document loaded;
    loaded.deserialize_dwd(serialized);
    assert(loaded.line_count() == 2);
    assert(loaded.paragraph(0).double_spaced);
    assert(!loaded.paragraph(1).double_spaced);

    // insert_newline inherits double_spaced
    loaded.insert_newline({0, 5});
    assert(loaded.paragraph(1).double_spaced);

    // stats count double-spaced paragraphs as 2 lines for pagination
    Document paged;
    paged.set_lines_per_page(10);
    for (int i = 0; i < 6; ++i) {
        if (i > 0) paged.insert_newline({static_cast<std::size_t>(i - 1), 0});
        paged.paragraph(static_cast<std::size_t>(i)).double_spaced = true;
    }
    assert(paged.stats().pages == 2);

    // Editor toggle, undo, visual rows, and cursor row skipping spacer
    Editor ed;
    for (char c : std::string("Line One")) ed.insert_char(c);
    ed.insert_newline();
    for (char c : std::string("Line Two")) ed.insert_char(c);
    ed.set_cursor({0, 0}, false);
    ed.toggle_double_spacing();
    assert(ed.document().paragraph(0).double_spaced);
    assert(!ed.document().paragraph(1).double_spaced);

    auto rows = ed.build_visual_rows(40);
    assert(rows.size() == 3);
    assert(!rows[0].is_spacing_blank);
    assert(rows[1].is_spacing_blank);
    assert(!rows[2].is_spacing_blank);

    int vcol = 0;
    ed.set_cursor({0, 4}, false);
    assert(ed.cursor_visual_row(rows, vcol) == 0);
    assert(vcol == 4);
    ed.set_cursor({1, 2}, false);
    assert(ed.cursor_visual_row(rows, vcol) == 2);
    assert(vcol == 2);

    assert(ed.undo());
    assert(!ed.document().paragraph(0).double_spaced);

    // App Alt+D hotkey and status bar indicator
    App app;
    for (char c : std::string("Hello")) app.handle_key({KeyCode::Char, c});
    app.handle_key({KeyCode::AltD, 'd'});
    assert(app.editor().document().paragraph(0).double_spaced);
    Screen screen(80, 25);
    app.render_frame(screen);
    std::string ansi = screen.render_ansi();
    assert(ansi.find("DBL") != std::string::npos);
}

static void test_settings_persistence() {
    std::filesystem::path tmp_path = std::filesystem::temp_directory_path() / "dosword_test_settings.conf";
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    {
        App app;
        assert(!app.load_settings(tmp_path.string()));
        assert(app.theme() == DosTheme::ClassicBlue);
        assert(app.show_ruler());

        // Changing settings persists automatically once settings path is set
        app.handle_key({KeyCode::F10, 0}); // -> Monochrome
        app.handle_key({KeyCode::F9, 0});  // -> Ruler OFF
        app.handle_key({KeyCode::AltD, 'd'}); // -> Double spacing ON
        app.editor().document().set_margins(5, 65);
        app.handle_key({KeyCode::Escape, 0});
        app.handle_key({KeyCode::Char, 'F'});
        app.handle_key({KeyCode::Char, 'M'});
        app.handle_key({KeyCode::Enter, '\n'});
        assert(app.theme() == DosTheme::Monochrome);
        assert(!app.show_ruler());
        assert(app.default_double_spaced());
        assert(app.default_left_margin() == 5);
        assert(app.default_right_margin() == 65);
        assert(app.editor().document().paragraph(0).double_spaced);
    }

    {
        App reloaded;
        assert(reloaded.load_settings(tmp_path.string()));
        assert(reloaded.theme() == DosTheme::Monochrome);
        assert(!reloaded.show_ruler());
        assert(reloaded.default_double_spaced());
        assert(reloaded.default_left_margin() == 5);
        assert(reloaded.default_right_margin() == 65);
        assert(reloaded.editor().document().left_margin() == 5);
        assert(reloaded.editor().document().right_margin() == 65);
        assert(reloaded.editor().document().paragraph(0).double_spaced);
        assert(!reloaded.editor().document().dirty());

        // New document keeps the saved double-spacing and margin preferences
        reloaded.handle_key({KeyCode::CtrlN, 0});
        assert(reloaded.editor().document().paragraph(0).double_spaced);
        assert(reloaded.editor().document().left_margin() == 5);
        assert(reloaded.editor().document().right_margin() == 65);
        assert(!reloaded.editor().document().dirty());

        reloaded.handle_key({KeyCode::F10, 0}); // -> Amber
        assert(reloaded.theme() == DosTheme::Amber);
    }

    {
        App third;
        assert(third.load_settings(tmp_path.string()));
        assert(third.theme() == DosTheme::Amber);
        assert(!third.show_ruler());
        assert(third.default_double_spaced());
        assert(third.default_left_margin() == 5);
        assert(third.default_right_margin() == 65);
        assert(third.editor().document().paragraph(0).double_spaced);
    }

    std::filesystem::remove(tmp_path, ec);
}

static void test_word_count_and_spell_check() {
    // Write a tiny deterministic dictionary for unit testing
    std::filesystem::path dict_path = std::filesystem::temp_directory_path() / "dosword_test_dict.txt";
    {
        std::ofstream out(dict_path);
        out << "the\nquick\nbrown\nfox\njumps\nhello\nworld\n";
    }

    App app;
    assert(app.spell_checker().load_dictionary_file(dict_path.string()));
    for (char c : std::string("teh quick foxx")) {
        app.handle_key({KeyCode::Char, c});
    }

    // Status bar shows live word count
    Screen screen(80, 25);
    app.render_frame(screen);
    std::string ansi = screen.render_ansi();
    assert(ansi.find("W 3") != std::string::npos);

    // Trigger spell check with F11 -> finds "teh", suggests "the"
    app.handle_key({KeyCode::F11, 0});
    assert(app.mode() == AppMode::Dialog);
    app.render_frame(screen);
    ansi = screen.render_ansi();
    assert(ansi.find("Misspelled: teh") != std::string::npos);
    assert(ansi.find("[1] the") != std::string::npos);

    // Press '1' to fix "teh" -> "the" and advance to "foxx"
    app.handle_key({KeyCode::Char, '1'});
    assert(app.editor().document().paragraph(0).plain_text() == "the quick foxx");
    app.render_frame(screen);
    ansi = screen.render_ansi();
    assert(ansi.find("Misspelled: foxx") != std::string::npos);

    // Press 'I' to ignore "foxx" -> completes spell check and closes dialog
    app.handle_key({KeyCode::Char, 'I'});
    assert(app.mode() == AppMode::Editing);
    assert(app.editor().status_message().find("complete") != std::string::npos);

    // Clean up temp dictionary
    std::error_code ec;
    std::filesystem::remove(dict_path, ec);
}

int main() {
    test_document_insert_erase_stats();
    test_document_dwd_roundtrip();
    test_document_search_replace();
    test_editor_selection_scrap_undo();
    test_visual_wrap_and_render();
    test_double_spacing();
    test_settings_persistence();
    test_word_count_and_spell_check();
    std::cout << "All DOSWord tests passed!\n";
    return 0;
}
