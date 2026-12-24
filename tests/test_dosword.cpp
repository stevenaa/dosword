#include "dosword/app.hpp"
#include "dosword/document.hpp"
#include "dosword/editor.hpp"
#include "dosword/screen.hpp"

#include <cassert>
#include <cstdio>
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

int main() {
    test_document_insert_erase_stats();
    test_document_dwd_roundtrip();
    test_document_search_replace();
    test_editor_selection_scrap_undo();
    test_visual_wrap_and_render();
    std::cout << "All DOSWord tests passed!\n";
    return 0;
}
