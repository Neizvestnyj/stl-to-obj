#include "stl.h"

#include <iostream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace stl2obj;
using namespace std::string_view_literals;

const Triangle facet{{1, 2, 3}, {{{4, 5, 6}, {7, 8, 9}, {-10, 11, 12}}}, 0x1234};

constexpr auto ascii_stl = "  solid First solid \r\n"
                           "\tfacet\tnormal +1e+0 2.0 3E0\r\n"
                           " outer  loop\r\n"
                           "\tvertex 4 5 6\r\n"
                           "\tvertex 7 8 9\r\n"
                           "\tvertex -1e+1 11 12\r\n"
                           " endloop\tendfacet\r\n"
                           "endsolid First solid"sv;

std::string binary_stl(bool with_facet = true) {
    std::string data = "solid binary name";
    data.resize(84, '\0');
    if (with_facet) {
        data[80] = '\1';
        data.append("\x00\x00\x80\x3f" "\x00\x00\x00\x40" "\x00\x00\x40\x40"
                    "\x00\x00\x80\x40" "\x00\x00\xa0\x40" "\x00\x00\xc0\x40"
                    "\x00\x00\xe0\x40" "\x00\x00\x00\x41" "\x00\x00\x10\x41"
                    "\x00\x00\x20\xc1" "\x00\x00\x30\x41" "\x00\x00\x40\x41"
                    "\x34\x12"sv);
    }
    return data;
}

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Operation>
void expect_format_error(Operation operation, const char* message) {
    try {
        operation();
    } catch (const FormatError&) {
        return;
    }
    throw std::runtime_error(message);
}

StlDocument parse(std::string_view data, StlFormat mode = StlFormat::automatic,
                  const Progress& progress = {}) {
    std::istringstream input{std::string(data)};
    return read_stl(input, mode, progress);
}

std::string encode(const MeshDocument& document, StlFormat format) {
    std::ostringstream output;
    write_stl(output, document, format);
    return output.str();
}

void check_facet(const Triangle& actual, const Triangle& expected, std::uint16_t attribute) {
    check(actual.normal == expected.normal, "facet normal coordinates changed order or value");
    check(actual.vertices == expected.vertices, "facet vertex coordinates changed order or value");
    check(actual.attribute == attribute, "facet attribute changed value");
}

void test_binary() {
    const auto bytes = binary_stl();
    for (const auto mode : {StlFormat::automatic, StlFormat::binary}) {
        const auto document = parse(bytes, mode);
        check(document.format == StlFormat::binary, "solid prefix misidentified a binary STL");
        check(document.mesh.name == "solid binary name",
              "binary header did not supply the display name");
        check(document.mesh.triangles.size() == 1, "binary facet count was decoded incorrectly");
        check_facet(document.mesh.triangles.front(), facet, facet.attribute);
        check(encode(document.mesh, StlFormat::binary) == bytes,
              "binary encoding changed the little-endian fixture");
    }

    const auto empty_bytes = binary_stl(false);
    const auto empty = parse(empty_bytes);
    check(empty.format == StlFormat::binary && empty.mesh.triangles.empty(),
          "zero-facet binary STL was misread");
    check(encode(empty.mesh, StlFormat::binary) == empty_bytes,
          "zero-facet binary STL has the wrong encoding");

    expect_format_error([&] { parse(bytes, StlFormat::ascii); }, "ASCII mode accepted binary STL");
    expect_format_error([&] { parse(bytes.substr(0, 83), StlFormat::binary); }, "incomplete binary header accepted");
    expect_format_error([&] { parse(bytes.substr(0, 133)); }, "incomplete binary facet accepted");
    expect_format_error([&] { parse(bytes + '\0', StlFormat::binary); }, "trailing binary byte accepted");

    auto invalid = bytes;
    invalid.replace(84, 4, "\x00\x00\x80\x7f"sv);
    expect_format_error([&] { parse(invalid); }, "nonfinite normal coordinate accepted");
    invalid = bytes;
    invalid.replace(104, 4, "\x00\x00\xc0\x7f"sv);
    expect_format_error([&] { parse(invalid); }, "nonfinite vertex coordinate accepted");
}

void test_limits() {
    ConversionLimits limits;
    limits.max_vertices = 2;
    const auto data = binary_stl();
    check(data.size() == 134, "expected a single-facet binary STL");
    std::istringstream binary(data);
    try {
        read_stl(binary, StlFormat::automatic, {}, limits);
        check(false, "binary STL ignored vertex limit");
    } catch (const FormatError& error) {
        check(error.issue == MeshIssue::limit && error.violation.limit == "max_vertices" &&
                  error.violation.maximum == 2 && error.violation.observed == 3,
              "wrong vertex limit diagnostic");
        check(binary.tellg() == std::streampos(84), "read a facet before checking the limit");
    }

    std::istringstream truncated(data.substr(0, 84));
    try {
        read_stl(truncated, StlFormat::binary, {}, limits);
        check(false, "accepted a truncated binary STL");
    } catch (const FormatError& error) {
        check(error.issue == MeshIssue::malformed, "count checked before binary size");
    }

    limits.max_input_bytes = ascii_stl.size();
    limits.max_vertices = 3;
    std::istringstream ascii{std::string(ascii_stl)};
    check(read_stl(ascii, StlFormat::automatic, {}, limits).mesh.triangles.size() == 1,
          "STL probe counted twice against byte limit");
}

void test_ascii() {
    for (const auto mode : {StlFormat::automatic, StlFormat::ascii}) {
        const auto document = parse(ascii_stl, mode);
        check(document.format == StlFormat::ascii, "ASCII STL was misidentified");
        check(document.mesh.name == "First solid", "ASCII solid name was not trimmed");
        check(document.mesh.triangles.size() == 1, "ASCII facet count was decoded incorrectly");
        check_facet(document.mesh.triangles.front(), facet, 0);
    }

    const auto empty = parse("solid\nendsolid\n", StlFormat::ascii);
    check(empty.mesh.triangles.empty() && empty.mesh.name == "mesh",
          "unnamed empty ASCII STL was misread");

    const auto another = "\n\nsolid second\nfacet normal 0 0 0\nouter loop\n"
                         "vertex 1 0 0\nvertex 0 1 0\nvertex 0 0 1\nendloop\nendfacet\nendsolid second\n";
    const auto multiple = parse(std::string(ascii_stl) + another);
    check(multiple.mesh.name == "First solid", "multiple solids changed the display name");
    check(multiple.mesh.triangles.size() == 2, "multiple solids did not concatenate facets");
    check_facet(multiple.mesh.triangles.front(), facet, 0);
    check(multiple.mesh.triangles.back().vertices.front() == Point{1, 0, 0},
          "solids were not parsed in order");

    expect_format_error([] { parse(ascii_stl, StlFormat::binary); }, "binary mode accepted ASCII STL");
    expect_format_error([] { parse(""); }, "empty input was accepted as STL");
    expect_format_error([] { parse("solid sample\n"); }, "missing endsolid accepted");
    expect_format_error([] { parse(ascii_stl.substr(0, ascii_stl.find("endfacet"))); }, "partial facet accepted");
    for (const std::string_view token : {"NaN", "1foo", "+-1", "0x1", "1e50"}) {
        auto invalid = std::string(ascii_stl);
        invalid.replace(invalid.find("+1e+0"), std::string_view("+1e+0").size(), token);
        expect_format_error([&] { parse(invalid); }, "malformed coordinate token accepted");
    }
    expect_format_error([] { parse("solid sample\nendsolid sample\xff\n"); }, "non-ASCII solid name accepted");
    expect_format_error([] { parse("solid sample\nendsolid\nunknown"); }, "trailing ASCII tokens accepted");
}

class DecimalComma : public std::numpunct<char> {
    char do_decimal_point() const override { return ','; }
};

class RejectWrites : public std::streambuf {
    std::streamsize xsputn(const char*, std::streamsize) override { return 0; }
};

void test_writing() {
    Triangle precise = facet;
    precise.normal = {1.00000012f, -3.14159274f, std::numeric_limits<float>::denorm_min()};
    precise.vertices.back().back() = std::numeric_limits<float>::max();
    const MeshDocument document{{precise}, "\t sample\nname\r"};

    const auto output = encode(document, StlFormat::ascii);
    const auto roundtrip = parse(output, StlFormat::ascii);
    check(roundtrip.mesh.name == "sample name", "output solid name retained whitespace controls");
    check(roundtrip.mesh.triangles.size() == 1, "ASCII round-trip changed the facet count");
    check_facet(roundtrip.mesh.triangles.front(), precise, 0);
    check(output.find(',') == std::string::npos, "ASCII output inherited the decimal comma locale");

    expect_format_error([&] { encode(document, StlFormat::automatic); }, "automatic output mode accepted");
    auto invalid = document;
    invalid.triangles.front().vertices[1][2] = std::numeric_limits<float>::infinity();
    for (const auto format : {StlFormat::ascii, StlFormat::binary}) {
        expect_format_error([&] { encode(invalid, format); }, "nonfinite output coordinate accepted");
        RejectWrites buffer;
        std::ostream failing_output(&buffer);
        bool failed = false;
        try {
            write_stl(failing_output, document, format);
        } catch (const std::ios_base::failure&) {
            failed = true;
        }
        check(failed, "output stream failure ignored");
    }
}

struct Cancellation {
    int value;
};

void check_cancellation(std::string_view data, std::size_t cancel_at) {
    try {
        parse(data, StlFormat::automatic, [cancel_at](std::size_t done, std::size_t) {
            if (done == cancel_at) {
                throw Cancellation{42};
            }
        });
    } catch (const Cancellation& error) {
        check(error.value == 42, "cancellation payload was changed");
        return;
    }
    throw std::runtime_error("cancellation did not propagate");
}

void test_progress() {
    using Update = std::pair<std::size_t, std::size_t>;
    std::vector<Update> updates;
    const Progress progress = [&](std::size_t done, std::size_t total) { updates.emplace_back(done, total); };

    const auto bytes = binary_stl();
    parse(bytes, StlFormat::binary, progress);
    check(updates == std::vector<Update>{{0, 1}, {1, 1}}, "binary progress missed start or completion");
    updates.clear();
    parse(ascii_stl, StlFormat::ascii, progress);
    check(updates == std::vector<Update>{{0, 0}, {1, 0}, {1, 1}}, "ASCII progress missed start or completion");

    check_cancellation(bytes, 0);
    check_cancellation(bytes, 1);
    check_cancellation(binary_stl(false), 0);
    check_cancellation(ascii_stl, 0);
    check_cancellation(ascii_stl, 1);
    check_cancellation("solid\nendsolid\n", 0);
}

} // namespace

int main() {
    try {
        std::locale::global(std::locale(std::locale::classic(), new DecimalComma));
        test_binary();
        test_limits();
        test_ascii();
        test_writing();
        test_progress();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
