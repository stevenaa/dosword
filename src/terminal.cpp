#include "dosword/terminal.hpp"

#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

namespace dosword {

namespace {

struct termios g_orig_termios;
bool g_have_orig_termios = false;
volatile sig_atomic_t g_resized = 0;

void handle_winch(int) {
    g_resized = 1;
}

KeyCode char_to_alt(char c) {
    char lc = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    switch (lc) {
        case 'b': return KeyCode::AltB;
        case 'c': return KeyCode::AltC;
        case 'd': return KeyCode::AltD;
        case 'e': return KeyCode::AltE;
        case 'f': return KeyCode::AltF;
        case 'g': return KeyCode::AltG;
        case 'h': return KeyCode::AltH;
        case 'i': return KeyCode::AltI;
        case 'j': return KeyCode::AltJ;
        case 'l': return KeyCode::AltL;
        case 'o': return KeyCode::AltO;
        case 'p': return KeyCode::AltP;
        case 'q': return KeyCode::AltQ;
        case 'r': return KeyCode::AltR;
        case 's': return KeyCode::AltS;
        case 't': return KeyCode::AltT;
        case 'u': return KeyCode::AltU;
        case 'v': return KeyCode::AltV;
        case 'w': return KeyCode::AltW;
        case 'x': return KeyCode::AltX;
        case 'y': return KeyCode::AltY;
        case 'z': return KeyCode::AltZ;
        default: return KeyCode::None;
    }
}

} // namespace

Terminal::Terminal() = default;

Terminal::~Terminal() {
    shutdown();
}

bool Terminal::init() {
    if (active_) return true;
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        return false;
    }
    if (tcgetattr(STDIN_FILENO, &g_orig_termios) == -1) {
        return false;
    }
    g_have_orig_termios = true;

    struct termios raw = g_orig_termios;
    raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_oflag &= ~(OPOST);
    raw.c_cflag |= (CS8);
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 1;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
        return false;
    }

    std::signal(SIGWINCH, handle_winch);
    active_ = true;
    refresh_size();

    // Enter alternate screen buffer and hide cursor until rendered.
    write_raw("\x1b[?1049h\x1b[2J\x1b[H\x1b[?25l");
    flush();
    return true;
}

void Terminal::shutdown() {
    if (!active_) return;
    write_raw("\x1b[0m\x1b[?25h\x1b[?1049l");
    flush();
    if (g_have_orig_termios) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig_termios);
    }
    active_ = false;
}

void Terminal::refresh_size() {
    struct winsize ws {};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        cols_ = ws.ws_col;
        rows_ = ws.ws_row;
    } else {
        cols_ = 80;
        rows_ = 25;
    }
    if (cols_ < 40) cols_ = 40;
    if (rows_ < 12) rows_ = 12;
}

void Terminal::write_raw(const std::string& data) {
    if (data.empty()) return;
    std::size_t off = 0;
    while (off < data.size()) {
        ssize_t n = ::write(STDOUT_FILENO, data.data() + off, data.size() - off);
        if (n <= 0) {
            if (errno == EINTR) continue;
            break;
        }
        off += static_cast<std::size_t>(n);
    }
}

void Terminal::flush() {
    // Unbuffered POSIX writes already flush immediately.
}

bool Terminal::read_byte(unsigned char& out, int timeout_ms) {
    struct pollfd pfd {};
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;
    int rc = ::poll(&pfd, 1, timeout_ms);
    if (rc <= 0) return false;
    ssize_t n = ::read(STDIN_FILENO, &out, 1);
    return n == 1;
}

KeyEvent Terminal::parse_escape_seq() {
    unsigned char b1 = 0;
    if (!read_byte(b1, 35)) {
        return KeyEvent{KeyCode::Escape, 0};
    }

    if (b1 == '[') {
        std::string seq;
        unsigned char b = 0;
        while (read_byte(b, 25)) {
            seq.push_back(static_cast<char>(b));
            if ((b >= '@' && b <= '~')) break;
            if (seq.size() > 16) break;
        }
        if (seq == "A") return {KeyCode::Up, 0};
        if (seq == "B") return {KeyCode::Down, 0};
        if (seq == "C") return {KeyCode::Right, 0};
        if (seq == "D") return {KeyCode::Left, 0};
        if (seq == "H" || seq == "1~" || seq == "7~") return {KeyCode::Home, 0};
        if (seq == "F" || seq == "4~" || seq == "8~") return {KeyCode::End, 0};
        if (seq == "2~") return {KeyCode::Insert, 0};
        if (seq == "3~") return {KeyCode::Delete, 0};
        if (seq == "5~") return {KeyCode::PageUp, 0};
        if (seq == "6~") return {KeyCode::PageDown, 0};
        if (seq == "1;2A") return {KeyCode::ShiftUp, 0};
        if (seq == "1;2B") return {KeyCode::ShiftDown, 0};
        if (seq == "1;2C") return {KeyCode::ShiftRight, 0};
        if (seq == "1;2D") return {KeyCode::ShiftLeft, 0};
        if (seq == "1;2H") return {KeyCode::ShiftHome, 0};
        if (seq == "1;2F") return {KeyCode::ShiftEnd, 0};
        if (seq == "11~") return {KeyCode::F1, 0};
        if (seq == "12~") return {KeyCode::F2, 0};
        if (seq == "13~") return {KeyCode::F3, 0};
        if (seq == "14~") return {KeyCode::F4, 0};
        if (seq == "15~") return {KeyCode::F5, 0};
        if (seq == "17~") return {KeyCode::F6, 0};
        if (seq == "18~") return {KeyCode::F7, 0};
        if (seq == "19~") return {KeyCode::F8, 0};
        if (seq == "20~") return {KeyCode::F9, 0};
        if (seq == "21~") return {KeyCode::F10, 0};
        if (seq == "23~") return {KeyCode::F11, 0};
        if (seq == "24~") return {KeyCode::F12, 0};
        return {KeyCode::None, 0};
    }

    if (b1 == 'O') {
        unsigned char b2 = 0;
        if (!read_byte(b2, 25)) return {KeyCode::Escape, 0};
        if (b2 == 'P') return {KeyCode::F1, 0};
        if (b2 == 'Q') return {KeyCode::F2, 0};
        if (b2 == 'R') return {KeyCode::F3, 0};
        if (b2 == 'S') return {KeyCode::F4, 0};
        if (b2 == 'H') return {KeyCode::Home, 0};
        if (b2 == 'F') return {KeyCode::End, 0};
        return {KeyCode::None, 0};
    }

    KeyCode alt = char_to_alt(static_cast<char>(b1));
    if (alt != KeyCode::None) {
        return {alt, static_cast<char>(b1)};
    }
    return {KeyCode::None, 0};
}

KeyEvent Terminal::read_key() {
    while (true) {
        if (g_resized) {
            g_resized = 0;
            refresh_size();
            return {KeyCode::None, 0};
        }
        unsigned char c = 0;
        if (!read_byte(c, 120)) {
            continue;
        }
        if (c == 0x1b) {
            return parse_escape_seq();
        }
        if (c == '\r' || c == '\n') return {KeyCode::Enter, '\n'};
        if (c == 127 || c == 8) return {KeyCode::Backspace, 0};
        if (c == '\t') return {KeyCode::Tab, '\t'};
        if (c >= 1 && c <= 26) {
            switch (c) {
                case 1:  return {KeyCode::CtrlA, 0};
                case 2:  return {KeyCode::CtrlB, 0};
                case 3:  return {KeyCode::CtrlC, 0};
                case 4:  return {KeyCode::CtrlD, 0};
                case 5:  return {KeyCode::CtrlE, 0};
                case 6:  return {KeyCode::CtrlF, 0};
                case 7:  return {KeyCode::CtrlG, 0};
                case 8:  return {KeyCode::CtrlH, 0};
                case 11: return {KeyCode::CtrlK, 0};
                case 12: return {KeyCode::CtrlL, 0};
                case 14: return {KeyCode::CtrlN, 0};
                case 15: return {KeyCode::CtrlO, 0};
                case 16: return {KeyCode::CtrlP, 0};
                case 17: return {KeyCode::CtrlQ, 0};
                case 18: return {KeyCode::CtrlR, 0};
                case 19: return {KeyCode::CtrlS, 0};
                case 21: return {KeyCode::CtrlU, 0};
                case 22: return {KeyCode::CtrlV, 0};
                case 23: return {KeyCode::CtrlW, 0};
                case 24: return {KeyCode::CtrlX, 0};
                case 25: return {KeyCode::CtrlY, 0};
                case 26: return {KeyCode::CtrlZ, 0};
                default: return {KeyCode::None, 0};
            }
        }
        if (c >= 32 && c < 127) {
            return {KeyCode::Char, static_cast<char>(c)};
        }
    }
}

} // namespace dosword
