#include "conversion.h"
#include "obj.h"
#include "stl.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;
using namespace stl2obj;

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void check_success(const ConversionResult& result) {
    if (result.code != 0) {
        throw std::runtime_error(result.message);
    }
}

std::string bytes(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    check(static_cast<bool>(input), "cannot open test output");
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void check_mesh(const Mesh& mesh, const std::array<Point, 3>& expected) {
    check(mesh.size() == 1, "round trip lost the triangle");
    check(mesh.front().vertices == expected, "round trip changed the coordinates or winding");
    check(mesh.front().normal == Point{0, 0, 1}, "round trip changed the normal");
}

void check_default_options(const fs::path& source) {
    ConversionOptions options{};
    check(!options.debug, "conversion options enabled debug by default");
    check_success(convert_file(source, "options.obj", options));
    check_success(convert_file(source, "legacy-options.obj", false));
    check(bytes("options.obj") == bytes("legacy-options.obj"),
          "default conversion options changed output");
}

void check_round_trips(const fs::path& fixtures) {
    const std::array<Point, 3> baseline{{{1, 2, 4}, {5, 2, 4}, {1, 8, 4}}};
    check_success(convert_file(fixtures / "triangle-binary.stl", "mesh.OBJ", false));
    std::ifstream mesh_input("mesh.OBJ");
    check_mesh(read_obj(mesh_input), baseline);
    mesh_input.close();
    check_success(convert_file("mesh.OBJ", "round-trip.stl", false));
    std::ifstream stl_input("round-trip.stl", std::ios::binary);
    check_mesh(read_stl(stl_input).mesh.triangles, baseline);

    const std::array<Point, 3> shifted{{{-3, 5, 7}, {1, 5, 7}, {-3, 9, 7}}};
    const fs::path unicode_input = fs::path(u8"\u0432\u0445\u043e\u0434.obj");
    const fs::path unicode_output = fs::path(u8"\u0432\u044b\u0445\u043e\u0434.STL");
    std::ofstream(unicode_input) << "v -3 5 7\nv 1 5 7\nv -3 9 7\nf -3 -2 -1 # face 4\n";
    check_success(convert_file(unicode_input, unicode_output, false));
    std::ifstream shifted_input(unicode_output, std::ios::binary);
    check_mesh(read_stl(shifted_input).mesh.triangles, shifted);
    shifted_input.close();
    check_success(convert_file(unicode_output, "shifted-round-trip.obj", false));
    std::ifstream obj_input("shifted-round-trip.obj");
    check_mesh(read_obj(obj_input), shifted);
}

void check_failures(const fs::path& fixtures) {
    struct ProgressState { int count{}; };
    ProgressState state;
    const auto cancel = [](int increment, void* context) noexcept {
        auto& current = *static_cast<ProgressState*>(context);
        current.count += increment;
        return 1;
    };
    std::ofstream("existing.obj") << "sentinel";
    const auto stopped = convert_file(fixtures / "triangle-ascii.stl", "existing.obj",
                                      false, cancel, &state);
    check(stopped.error == ConversionError::cancelled && state.count == 1,
          "progress cancellation was ignored");
    check(bytes("existing.obj") == "sentinel", "cancellation replaced an existing file");

    state.count = 0;
    const auto cancel_late = [](int increment, void* context) noexcept {
        auto& current = *static_cast<ProgressState*>(context);
        current.count += increment;
        return current.count == 95 ? 1 : 0;
    };
    const auto stopped_late = convert_file(fixtures / "triangle-ascii.stl", "existing.obj",
                                           false, cancel_late, &state);
    check(stopped_late.error == ConversionError::cancelled && state.count == 95,
          "late progress cancellation was ignored");
    check(bytes("existing.obj") == "sentinel", "late cancellation replaced an existing file");

    std::ofstream("invalid.stl") << "solid bad\nfacet normal 0 0 1\n";
    const auto invalid = convert_file("invalid.stl", "existing.obj", false);
    check(invalid.error == ConversionError::format, "malformed STL did not fail");
    check(invalid.issue == MeshIssue::malformed, "missing malformed issue");
    check(bytes("existing.obj") == "sentinel", "malformed STL replaced an existing file");

    const auto missing = convert_file("missing-source.obj", "existing.stl", false);
    check(missing.error == ConversionError::io && missing.code == -1, "missing input did not fail");

    const auto in_place = transcode_stl_utf8("invalid.stl", "invalid.stl", "AUTO", nullptr, nullptr);
    check(in_place.error == ConversionError::invalid_argument, "in-place conversion was accepted");

    fs::remove("same-file.stl");
    fs::create_hard_link("invalid.stl", "same-file.stl");
    const auto alias = transcode_stl_utf8("invalid.stl", "same-file.stl", "AUTO", nullptr, nullptr);
    check(alias.error == ConversionError::invalid_argument, "hard-linked destination was accepted");
}

void check_validation() {
    ConversionOptions options;
    options.strict = true;
    std::ofstream("empty.obj") << "# empty";
    const auto empty = convert_file("empty.obj", "empty.stl", options);
    check(empty.code == -1 && empty.issue == MeshIssue::empty, "strict accepted empty OBJ");
    const std::string binary(84, '\0');
    const auto result = transcode_stl_bytes_result(binary.data(), binary.size(), "BIN", options);
    check(result.status.issue == MeshIssue::empty && result.data.empty(),
          "strict accepted empty STL");

    const std::string face = "v 0 0 0\nv 1 0 0\nv 2 0 0\nf 1 2 3";
    const auto invalid = convert_bytes_result(face.data(), face.size(), true, {});
    check(invalid.status.issue == MeshIssue::degenerate, "lost degenerate issue");
    try {
        convert_bytes(face.data(), face.size(), true);
        check(false, "string adapter accepted degenerate OBJ");
    } catch (const std::invalid_argument& error) {
        check(invalid.status.message == error.what(), "string adapter changed the error message");
    }
}

void check_limits(const fs::path& source) {
    ConversionOptions options;
    const auto data = bytes(source);
    options.limits.max_input_bytes = data.size() - 1;
    std::ofstream("limited.obj") << "sentinel";
    const auto file = convert_file(source, "limited.obj", options);
    const auto memory = convert_bytes_result(data.data(), data.size(), false, options);
    check(file.issue == MeshIssue::limit && memory.status.issue == file.issue &&
              file.message == memory.status.message && file.violation.observed == data.size(),
          "file and byte limits differ");
    check(memory.data.empty() && bytes("limited.obj") == "sentinel", "limit published output");

    options.limits.max_triangles = std::numeric_limits<std::uint64_t>::max();
    try {
        options.limits.check_triangles(*options.limits.max_triangles - 1, 2);
        check(false, "triangle counter wrapped");
    } catch (const FormatError& error) {
        check(error.issue == MeshIssue::limit, "counter overflow bypassed the limit");
    }
}

void check_parallel(const fs::path& source) {
    std::ofstream("tmp.stl") << "unrelated file";
    auto a = std::async(std::launch::async, [&] { return convert_file(source, "a.obj", false); });
    auto b = std::async(std::launch::async, [&] { return convert_file(source, "b.obj", false); });
    check_success(a.get());
    check_success(b.get());
    check(bytes("a.obj") == bytes("b.obj"), "concurrent conversion produced different output");
    check(bytes("tmp.stl") == "unrelated file", "unrelated temporary file was replaced");
}

} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 2, "expected the test fixtures directory");
        const fs::path fixtures = argv[1];
        check_default_options(fixtures / "triangle-ascii.stl");
        check_round_trips(fixtures);
        check_failures(fixtures);
        check_validation();
        check_limits(fixtures / "triangle-binary.stl");
        check_parallel(fixtures / "triangle-ascii.stl");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
