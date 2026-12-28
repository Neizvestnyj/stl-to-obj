#include "obj.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using stl2obj::Mesh;
using stl2obj::Point;
using stl2obj::Triangle;

void check(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

Mesh parse(std::string_view text) {
    std::istringstream input{std::string(text)};
    return stl2obj::read_obj(input);
}

std::string rejection_message(std::string_view text) {
    try {
        parse(text);
    } catch (const stl2obj::FormatError& error) {
        return error.what();
    }
    throw std::runtime_error("Accepted invalid OBJ input: " + std::string(text));
}

void expect_rejected(std::string_view text, const char* expected) {
    const auto message = rejection_message(text);
    check(message.find(expected) != std::string::npos, message);
}

void face_forms() {
    const std::string obj = "\xEF\xBB\xBF# model\r\n"
                            "v +1.25e2 -2e1 +.5 # first point\r\n"
                            "\tv 127 -20 .5\r\n"
                            "v 125 -18 5e-1\r\n"
                            "vt .25\r\n"
                            "vt 0 1\r\n"
                            "vt +.5 0 1\r\n"
                            "vn 0 0 -1\r\n"
                            "mtllib example.mtl\r\n"
                            "o specimen\r\n"
                            "g original\r\n"
                            "usemtl example\r\n"
                            "l 1 2\r\n"
                            "f +1 2 3# bare indices\r\n"
                            "f -3/-3 -2/-2 -1/-1\r\n"
                            "f 1//-1 2//1 3//1\r\n"
                            "f 1/1/1 2/2/1 3/3/-1";
    std::istringstream input(obj);
    std::vector<std::pair<std::size_t, std::size_t>> progress;
    const auto mesh = stl2obj::read_obj(input, [&](std::size_t done, std::size_t total) {
        progress.emplace_back(done, total);
    });
    check(mesh.size() == 4, "Expected four OBJ face forms");
    const std::array<Point, 3> expected{{{125, -20, .5f}, {127, -20, .5f}, {125, -18, .5f}}};
    for (const auto& facet : mesh) {
        check(facet.vertices == expected, "OBJ vertex coordinates or winding changed");
        check(facet.normal == Point{0, 0, 1}, "OBJ winding should determine the STL facet normal");
    }
    check(progress.size() > 2, "Expected progress during OBJ reading");
    check(progress.front() == std::pair(std::size_t{}, obj.size()), "Expected initial byte progress");
    check(progress.back() == std::pair(obj.size(), obj.size()), "Expected final byte progress");
    for (std::size_t index = 1; index < progress.size(); ++index) {
        check(progress[index].first >= progress[index - 1].first, "OBJ progress went backwards");
    }
}

void unseekable_input() {
    class Unseekable : public std::stringbuf {
    public:
        using std::stringbuf::stringbuf;

        pos_type seekoff(off_type, std::ios::seekdir, std::ios::openmode) override {
            return pos_type(off_type(-1));
        }
    };
    Unseekable buffer("# one\n# two\n");
    std::istream input(&buffer);
    std::vector<std::pair<std::size_t, std::size_t>> updates;
    const auto mesh = stl2obj::read_obj(input, [&](std::size_t done, std::size_t total) {
        updates.emplace_back(done, total);
    });
    check(mesh.empty(), "Expected an empty mesh for OBJ comments");
    check(updates.front() == std::pair(std::size_t{0}, std::size_t{0}), "Expected unknown stream length");
    check(updates.back() == std::pair(std::size_t{2}, std::size_t{2}), "Expected completed line progress");
}

void check_limits() {
    const std::string crossing = "v 0 0 0\nv 4 4 0\nv 0 3 0\nv 3 0 0\nf 1 2 3 4";
    for (const bool face_limit : {true, false}) {
        std::istringstream input(crossing);
        stl2obj::ConversionLimits limits;
        if (face_limit) {
            limits.max_face_vertices = 3;
        } else {
            limits.max_triangles = 1;
        }
        try {
            stl2obj::read_obj(input, {}, limits);
            check(false, "accepted an oversized polygon");
        } catch (const stl2obj::FormatError& error) {
            check(error.issue == stl2obj::MeshIssue::limit, "polygon checks preceded limits");
            check(error.violation.observed == (face_limit ? 4u : 2u), "incorrect polygon count");
        }
    }

    // Simulate growth after the initial size probe, with no newline before the limit.
    std::istringstream input("#");
    stl2obj::ConversionLimits limits;
    limits.max_input_bytes = 9000;
    const auto grow = [&](std::size_t done, std::size_t) {
        if (!done) {
            input.str("#" + std::string(20000, 'x'));
        }
    };
    try {
        stl2obj::read_obj(input, grow, limits);
        check(false, "growing OBJ input bypassed the byte limit");
    } catch (const stl2obj::FormatError& error) {
        check(error.issue == stl2obj::MeshIssue::limit && error.violation.observed == 9001,
              "missing limit for growing OBJ input");
        check(input.tellg() == std::streampos(9000), "read the rest of an oversized OBJ line");
    }

    input.str("prefix#");
    input.seekg(6);
    limits.max_input_bytes = 1;
    check(stl2obj::read_obj(input, {}, limits).empty(), "OBJ limit counted earlier stream bytes");
}

void triangulation() {
    const std::string source = "v 10 -20 -6\n"
                               "v 14 -20 2\n"
                               "v 14 -16 14\n"
                               "v 12 -18 4\n"
                               "v 10 -16 6\n";
    for (const bool reverse : {false, true}) {
        const auto mesh = parse(source + (reverse ? "f 5 4 3 2 1" : "f 1 2 3 4 5"));
        check(mesh.size() == 3, "Expected three triangles from a concave pentagon");
        const double winding = reverse ? -1 : 1;
        const double scale = winding / std::sqrt(14.);
        double twice_area{};
        for (const auto& triangle : mesh) {
            const auto& [a, b, c] = triangle.vertices;
            const double twice_triangle_area =
                (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
            check(winding * twice_triangle_area > 0, "A concave triangle crossed the boundary or flipped");
            twice_area += twice_triangle_area;
            check(std::abs(triangle.normal[0] + 2 * scale) < 1e-6 &&
                      std::abs(triangle.normal[1] + 3 * scale) < 1e-6 &&
                      std::abs(triangle.normal[2] - scale) < 1e-6,
                  "Expected a unit normal in the tilted plane");
        }
        check(twice_area == winding * 24, "Concave polygon area changed during triangulation");
    }

    const auto flat_edge =
        parse("v 0 0 0\nv 1 0 0\nv 2 0 0\nv 2 1 0\nv 0 1 0\nf 1 2 3 4 5\n");
    check(flat_edge.size() == 3, "A straight polygon edge may contain an intermediate vertex");
}

void wide_coordinate_range() {
    const std::string points = "v 1e30 1e30 0\nv 0 0 0\nv 1 0 0\nv 2 0 0\n";
    for (const std::string_view face : {"f 1 2 3", "f 2 3 1", "f 3 1 2"}) {
        const auto mesh = parse(points + std::string(face));
        check(mesh.size() == 1 && mesh[0].normal == Point{0, 0, 1},
              "Changing the first corner should preserve a large-scale triangle's normal");
    }

    const auto reversed = parse(points + "f 1 3 2");
    check(reversed[0].normal == Point{0, 0, -1}, "A wide coordinate range should preserve reverse winding");
    const auto polygon = parse(points + "f 1 2 3 4");
    check(polygon.size() == 2 && polygon[0].normal == Point{0, 0, 1} && polygon[1].normal == Point{0, 0, 1},
          "A large-scale polygon should retain every corner and normal");
}

void invalid_input() {
    expect_rejected("v 0 0\n", "vertex coordinates");
    const auto coordinate_error = rejection_message("# comment\nv 0x1 0 0\n");
    check(coordinate_error == "OBJ line 2: invalid coordinate", coordinate_error);
    expect_rejected("v 0 0 1e-\n", "invalid coordinate");
    expect_rejected("v 0 -nan 0\n", "invalid coordinate");
    expect_rejected("v 0 1e100 0\n", "invalid coordinate");
    expect_rejected("v 0 1.0x 0\n", "invalid coordinate");
    expect_rejected("vn 1 2\n", "normal coordinates");
    expect_rejected("vt\n", "texture coordinate");

    const std::string base = "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0\nvn 0 0 1\n";
    for (const std::string_view corner : {
             "0", "4", "-4", "-9223372036854775808", "9223372036854775808", "1.0",
             "+-1", "1/", "1//", "1/1/", "1/0", "1/2", "1//2", "1//-2", "1///1",
             "1/1/1/1", "/1/1",
         }) {
        const auto index_error = rejection_message(base + "f " + std::string(corner) + " 2 3");
        check(index_error == "OBJ line 6: invalid face index", index_error);
    }
    expect_rejected(base + "f 1 2", "at least three vertices");
    const auto message = rejection_message(base + "f 1 2 1");
    check(message == "OBJ line 6: degenerate triangle", message);
    expect_rejected(base + "v 0 0 1\nf 1 2 4 3", "nonplanar polygon");
    expect_rejected("v 0 0 0\nv 4 4 0\nv 0 3 0\nv 3 0 0\nf 1 2 3 4", "self-intersecting");
    expect_rejected("v 0 0 0\nv 2 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3 4", "overlapping");
}

std::string write(const Mesh& mesh, std::string_view name = "test mesh") {
    class CommaDecimal : public std::numpunct<char> {
    public:
        char do_decimal_point() const override {
            return ',';
        }
    };
    std::ostringstream output;
    output.imbue(std::locale(std::locale::classic(), new CommaDecimal));
    output << std::hexfloat;
    stl2obj::write_obj(output, mesh, name);
    check(std::use_facet<std::numpunct<char>>(output.rdbuf()->getloc()).decimal_point() == ',',
          "OBJ writer changed the caller's stream buffer locale");
    return output.str();
}

void welding_preserves_winding() {
    for (const float nearby_y : {0.f, -.00004f}) {
        const Mesh mesh{
            {{}, {{{0, nearby_y, 0}, {2, 0, 0}, {0, 2, 0}}}},
            {{}, {{{0, .00004f, 0}, {1, 0, 0}, {-1, 0, 0}}}},
        };
        const auto roundtrip = parse(write(mesh));
        check(roundtrip[1].vertices == mesh[1].vertices && roundtrip[1].normal == Point{0, 0, -1},
              "OBJ welding should preserve original coordinates if a face would collapse or reverse");
    }
}

void output_failure() {
    class ReadOnlyBuffer : public std::streambuf {
    public:
        ReadOnlyBuffer() = default;
    };
    ReadOnlyBuffer buffer;
    std::ostream output(&buffer);
    try {
        stl2obj::write_obj(output, {}, "test");
    } catch (const std::ios_base::failure&) {
        return;
    }
    throw std::runtime_error("OBJ writer did not report a stream failure");
}

void export_obj() {
    const float precise = std::nextafter(.125f, 1.f);
    const Mesh mesh{
        {{}, {{{.000099f, precise, 0}, {1, 0, 0}, {0, 1, 0}}}},
        {{}, {{{.000102f, precise, 0}, {1, 0, 0}, {-1, -1, 0}}}},
    };
    const std::string output = write(mesh, "safe\nf 8 9 10\r#comment\\");
    check(output.starts_with("o safe_f 8 9 10__comment_\n"), "Unsafe OBJ names can inject records");
    check(output.ends_with("f 1 2 3\nf 1 2 4\n"), "Nearby vertices across grid cells should be welded");
    check(output.find(',') == std::string::npos, "OBJ coordinates should use the classic locale");
    check(write(mesh) == write(mesh), "OBJ vertex indexing should be deterministic");
    const auto roundtrip = parse(output);
    check(roundtrip.front().vertices == mesh.front().vertices, "OBJ export should preserve float precision");
    check(roundtrip[1].vertices[0] == mesh.front().vertices[0], "OBJ welding should reuse one representative");

    const Point origin{0, 0, 0};
    const Point close{.00004f, 0, 0};
    const Point y{0, 1, 0};
    const Mesh short_edge{{{}, {origin, Point{1, 0, 0}, y}}, {{}, {close, origin, y}}};
    const auto short_edge_roundtrip = parse(write(short_edge));
    check(short_edge_roundtrip[1].vertices == short_edge[1].vertices,
          "Welding should preserve distinct corners of the same original face");

    const Point separated{.00008f, .00008f, 0};
    const Mesh diagonal{{{}, {origin, Point{1, 0, 0}, y}}, {{}, {separated, Point{1, 0, 0}, y}}};
    check(parse(write(diagonal))[1].vertices[0] == separated, "Welding should check the full distance");
    check(write({}, "") == "o stl2obj\n", "An empty mesh should have a default OBJ object name");

    Triangle bad = mesh[0];
    bad.vertices[0][0] = std::numeric_limits<float>::infinity();
    try {
        write({bad});
    } catch (const stl2obj::FormatError&) {
        return;
    }
    throw std::runtime_error("OBJ export accepted a nonfinite coordinate");
}

} // namespace

int main() {
    try {
        face_forms();
        unseekable_input();
        check_limits();
        triangulation();
        wide_coordinate_range();
        invalid_input();
        export_obj();
        welding_preserves_winding();
        output_failure();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
