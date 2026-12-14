#include "obj.h"

#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    std::istringstream input(std::string(reinterpret_cast<const char*>(data), size), std::ios::binary);
    try {
        stl2obj::read_obj(input);
    } catch (const stl2obj::FormatError&) {
        // Malformed input is expected.
    }
    return 0;
}
