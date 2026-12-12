#include "convert.h"
#include "mode.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

namespace fs = std::filesystem;

constexpr std::array<float, 12> triangle = {
    0, 0, 1,  // normal
    1, 2, 4,
    5, 2, 4,
    1, 8, 4,
};

struct Completion {
    int calls = 0;
    int code = -1;
};

void record_completion(int code, void* context) {
    if (context) {
        auto& completion = *static_cast<Completion*>(context);
        ++completion.calls;
        completion.code = code;
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

void require_success(const Completion& completion) {
    require(completion.calls == 1, "expected one completion callback");
    require(completion.code == 0, "conversion reported an error");
}

std::uint32_t read_u32(std::istream& input) {
    std::array<unsigned char, 4> bytes{};
    require(static_cast<bool>(input.read(reinterpret_cast<char*>(bytes.data()), bytes.size())),
            "expected four bytes in binary STL");
    return std::uint32_t{bytes[0]} | (std::uint32_t{bytes[1]} << 8) |
           (std::uint32_t{bytes[2]} << 16) | (std::uint32_t{bytes[3]} << 24);
}

void require_triangle_value(float actual, std::size_t component) {
    require(std::abs(actual - triangle[component]) < 1e-6f,
            "triangle coordinates or orientation differ");
}

void check_binary_triangle(const fs::path& output) {
    require(fs::file_size(output) == 134, "expected one 50-byte record after the STL header");
    std::ifstream input(output, std::ios::binary);
    input.seekg(80);
    require(read_u32(input) == 1, "expected one binary STL triangle");
    for (std::size_t component = 0; component < triangle.size(); ++component) {
        require_triangle_value(std::bit_cast<float>(read_u32(input)), component);
    }
    require(input.get() == 0 && input.get() == 0, "expected no STL attribute bytes");
}

void check_ascii_triangle(const fs::path& output) {
    std::ifstream input(output);
    const auto require_token = [&input](std::string_view expected) {
        std::string token;
        require(static_cast<bool>(input >> token) && token == expected,
                "expected token in ASCII STL: " + std::string(expected));
    };

    require_token("solid");
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    require_token("facet");
    require_token("normal");
    for (std::size_t component = 0; component < triangle.size(); ++component) {
        if (component == 3) {
            require_token("outer");
            require_token("loop");
        }
        if (component >= 3 && component % 3 == 0) {
            require_token("vertex");
        }
        float actual = 0;
        require(static_cast<bool>(input >> actual), "expected a number in ASCII STL");
        require_triangle_value(actual, component);
    }
    require_token("endloop");
    require_token("endfacet");
    require_token("endsolid");
}

void convert_mesh(const fs::path& input, const fs::path& output) {
    fs::remove(output);
    Completion completion;
    convert(input.string(), output.string(), true, record_completion, &completion, nullptr);
    require_success(completion);
}

void convert_mode(const fs::path& input, const fs::path& output, const std::string& mode) {
    fs::remove(output);
    Completion completion;
    const auto code = stl_mode_converter(input.string(), output.string(), mode, 1,
                                         record_completion, &completion, nullptr, false);
    require(code == 0, "STL mode conversion returned an error");
    require_success(completion);
}

void test_obj_to_stl(const fs::path& fixtures) {
    convert_mesh(fixtures / "triangle.obj", "triangle.stl");
    check_binary_triangle("triangle.stl");
}

void test_stl_modes(const fs::path& fixtures) {
    convert_mode(fixtures / "triangle-ascii.stl", "triangle-binary.stl", "ASCII");
    check_binary_triangle("triangle-binary.stl");

    convert_mode(fixtures / "triangle-binary.stl", "triangle-ascii.stl", "BIN");
    check_ascii_triangle("triangle-ascii.stl");
}

void test_empty_mesh(const fs::path& fixtures) {
    convert_mesh(fixtures / "empty.obj", "empty.stl");
    require(fs::file_size("empty.stl") == 84, "expected the header of an empty binary STL");
    std::ifstream binary("empty.stl", std::ios::binary);
    binary.seekg(80);
    require(read_u32(binary) == 0, "expected zero binary STL triangles");
    binary.close();

    convert_mesh("empty.stl", "empty.obj");
    std::ifstream obj("empty.obj");
    require(obj.is_open(), "expected an OBJ output file");
    std::string line;
    while (std::getline(obj, line)) {
        require(!line.starts_with("v ") && !line.starts_with("f "),
                "expected an OBJ without vertices and faces");
    }
    require(obj.eof(), "failed to read the empty OBJ");
}

}  // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 3, "expected a test name and a fixture directory");
        std::string_view test = argv[1];
        fs::path fixtures = argv[2];
        if (test == "obj_to_stl") {
            test_obj_to_stl(fixtures);
        } else if (test == "stl_modes") {
            test_stl_modes(fixtures);
        } else if (test == "empty_mesh") {
            test_empty_mesh(fixtures);
        } else {
            throw std::runtime_error("unknown native test");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
