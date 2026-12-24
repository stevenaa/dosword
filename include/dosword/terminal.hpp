#pragma once

#include "dosword/types.hpp"

#include <string>

namespace dosword {

class Terminal {
public:
    Terminal();
    ~Terminal();

    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    bool init();
    void shutdown();

    int cols() const { return cols_; }
    int rows() const { return rows_; }
    void refresh_size();

    KeyEvent read_key();
    void write_raw(const std::string& data);
    void flush();

private:
    bool read_byte(unsigned char& out, int timeout_ms);
    KeyEvent parse_escape_seq();

    bool active_ = false;
    int cols_ = 80;
    int rows_ = 25;
};

} // namespace dosword
