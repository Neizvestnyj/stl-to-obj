#include "inspection.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace stl2obj;
namespace fs = std::filesystem;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void check_inspection(const fs::path& path, StlFormat encoding) {
    std::ifstream input(path, std::ios::binary);
    check(static_cast<bool>(input), "could not open STL fixture");
    const std::string bytes{std::istreambuf_iterator<char>(input), {}};
    const auto file = inspect_mesh_file(path, MeshFormat::stl);
    const auto memory = inspect_mesh_bytes(bytes.data(), bytes.size(), MeshFormat::stl);
    for (const auto* result : {&file, &memory}) {
        check(result->status.error == ConversionError::none, "could not inspect STL fixture");
        check(result->encoding == encoding, "STL encoding mismatch");
        check(result->file_size == bytes.size(), "wrong input byte count");
        check(result->stats.triangles == 1, "wrong triangle count");
        check(result->stats.minimum == Point{1, 2, 4} && result->stats.maximum == Point{5, 8, 4} &&
                  result->stats.dimensions() == Dimensions{4, 6, 0},
              "wrong bounds or dimensions");
    }
}

void check_solid_events(const fs::path& path, StlFormat encoding,
                        const std::vector<std::size_t>& expected_starts) {
    std::ifstream input(path, std::ios::binary);
    std::vector<std::size_t> starts;
    std::vector<std::string> names;
    std::size_t triangles{};
    scan_stl(
        input, StlFormat::automatic, {}, {},
        [&](std::string_view name, StlFormat actual_encoding) {
            check(actual_encoding == encoding, "solid event reported the wrong STL encoding");
            starts.push_back(triangles);
            names.emplace_back(name);
        },
        [&](const Triangle&) { ++triangles; });
    check(starts == expected_starts, "solid events are missing or out of order");
    if (encoding == StlFormat::ascii) {
        check(names == std::vector<std::string>{"OpenSCAD_Model", "Test2"} && triangles == 8,
              "ASCII solid names or facet count changed");
    } else {
        check(!names.front().empty() && triangles == 1, "wrong binary solid name or facet count");
    }
}

void check_wide_dimensions() {
    const auto extent = std::numeric_limits<float>::max();
    MeshStats stats;
    stats.add({{0, 0, 1}, {{{-extent, 0, 0}, {extent, 0, 0}, {0, 1, 0}}}});
    check(stats.dimensions() == Dimensions{2.0 * extent, 1, 0}, "dimensions overflowed float32");
}

} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 2, "expected fixture directory");
        const fs::path fixtures = argv[1];
        check_inspection(fixtures / "triangle-ascii.stl", StlFormat::ascii);
        check_inspection(fixtures / "triangle-binary.stl", StlFormat::binary);
        check_solid_events(fixtures / "external" / "multiple_solids.stl", StlFormat::ascii, {0, 4});
        check_solid_events(fixtures / "triangle-binary.stl", StlFormat::binary, {0});
        check_wide_dimensions();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
