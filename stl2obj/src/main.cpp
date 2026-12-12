#include "conversion.h"

#include <exception>
#include <iostream>

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    if (argc != 3) {
        std::cerr << "Usage: stl2obj <source> <destination>\n";
        return 2;
    }

    try {
        const auto result = stl2obj::convert_file(argv[1], argv[2], true);
        if (result.code == 0) {
            return 0;
        }
        std::cerr << "stl2obj: " << result.message << '\n';
    } catch (const std::exception& error) {
        std::cerr << "stl2obj: " << error.what() << '\n';
    }
    return 1;
}
