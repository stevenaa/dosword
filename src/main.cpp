#include "dosword/app.hpp"

#include <iostream>
#include <string>

int main(int argc, char** argv) {
    dosword::App app;
    if (argc >= 2) {
        std::string arg = argv[1];
        if (arg == "--help" || arg == "-h") {
            std::cout << "DOSWord - Microsoft Word for MS-DOS 5.0 Clone\n"
                      << "Usage: dosword [file.dwd|file.txt]\n";
            return 0;
        }
        app.open_initial_file(arg);
    }
    return app.run();
}
