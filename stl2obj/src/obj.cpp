#include "obj.h"

#include "conversion.h"
#include "geometry/triangulation.h"
#include "geometry/welding.h"
#include "number.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <istream>
#include <limits>
#include <locale>
#include <ostream>
#include <string>

namespace stl2obj {
namespace {

std::string_view take_token(std::string_view& text) {
    constexpr std::string_view whitespace = " \t\r\n\v\f";
    const auto start = text.find_first_not_of(whitespace);
    if (start == std::string_view::npos) {
        text = {};
        return {};
    }
    text.remove_prefix(start);
    const auto end = text.find_first_of(whitespace);
    const auto token = text.substr(0, end);
    text.remove_prefix(token.size());
    return token;
}

std::string_view without_plus(std::string_view token) {
    if (token.starts_with('+')) {
        token.remove_prefix(1);
        if (token.starts_with('-') || token.starts_with('+')) {
            return {};
        }
    }
    return token;
}

float read_coordinate(std::string_view token) {
    float value{};
    if (parse_coordinate(token, value)) {
        return value;
    }
    throw FormatError("invalid coordinate");
}

std::size_t read_index(std::string_view token, std::size_t count) {
    token = without_plus(token);
    if (!token.empty()) {
        std::int64_t value{};
        const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
        if (result.ec == std::errc{} && result.ptr == token.data() + token.size() && value != 0) {
            if (value > 0) {
                const auto index = static_cast<std::uint64_t>(value - 1);
                if (index < count) {
                    return static_cast<std::size_t>(index);
                }
            } else {
                const auto index = static_cast<std::uint64_t>(-(value + 1));
                if (index < count) {
                    return count - static_cast<std::size_t>(index) - 1;
                }
            }
        }
    }
    throw FormatError("invalid face index");
}

struct Records {
    std::vector<Point> vertices;
    std::size_t textures{};
    std::size_t normals{};
};

enum class CoordinateKind { vertex, texture, normal };

void read_coordinates(CoordinateKind kind, std::string_view text, Records& records) {
    const std::size_t limit = kind == CoordinateKind::vertex ? 7 : 3;
    Point point{};
    std::size_t count{};
    for (auto token = take_token(text); !token.empty(); token = take_token(text)) {
        if (count == limit) {
            throw FormatError("too many coordinates");
        }
        const float value = read_coordinate(token);
        if (count < point.size()) {
            point[count] = value;
        }
        ++count;
    }

    if (kind == CoordinateKind::vertex) {
        // The optional vertex weight and common RGB(A) extensions leave XYZ intact.
        if (count < 3 || count == 5) {
            throw FormatError("invalid number of vertex coordinates");
        }
        records.vertices.push_back(point);
    } else if (kind == CoordinateKind::texture) {
        if (count == 0) {
            throw FormatError("missing texture coordinate");
        }
        ++records.textures;
    } else {
        if (count != 3) {
            throw FormatError("expected three normal coordinates");
        }
        ++records.normals;
    }
}

std::size_t face_vertex(std::string_view token, const Records& records) {
    const auto first_slash = token.find('/');
    const std::size_t vertex = read_index(token.substr(0, first_slash), records.vertices.size());
    if (first_slash != std::string_view::npos) {
        token.remove_prefix(first_slash + 1);
        const auto second_slash = token.find('/');
        const auto texture = token.substr(0, second_slash);
        if (!texture.empty() || second_slash == std::string_view::npos) {
            read_index(texture, records.textures);
        }
        if (second_slash != std::string_view::npos) {
            read_index(token.substr(second_slash + 1), records.normals);
        }
    }
    return vertex;
}

std::size_t remaining_bytes(std::streambuf& buffer, const ConversionLimits& limits) {
    const auto unknown = std::streampos(-1);
    const auto start = buffer.pubseekoff(0, std::ios::cur, std::ios::in);
    if (start == unknown) {
        return 0;
    }
    const auto end = buffer.pubseekoff(0, std::ios::end, std::ios::in);
    if (end == unknown) {
        return 0;
    }
    if (buffer.pubseekpos(start, std::ios::in) == unknown) {
        throw std::ios_base::failure("Could not restore OBJ input position");
    }
    if (end <= start) {
        return 0;
    }
    const auto size = static_cast<std::uint64_t>(end - start);
    limits.check_input(size);
    if (size > std::numeric_limits<std::size_t>::max()) {
        return 0;
    }
    return static_cast<std::size_t>(size);
}

std::string safe_name(std::string_view name) {
    std::string result(name);
    for (auto& character : result) {
        const auto byte = static_cast<unsigned char>(character);
        if (byte < 32 || byte == 127 || character == '#' || character == '\\') {
            character = '_';
        }
    }
    return result.find_first_not_of(' ') == std::string::npos ? "stl2obj" : result;
}

std::uint64_t scan_records(std::istream& input, const Progress& progress, std::size_t total,
                           const ConversionLimits& limits, const TriangleSink& triangle_sink) {
    if (progress) {
        progress(0, total);
    }
    std::size_t bytes{};
    std::size_t line_number{};
    std::string line;
    Records records;
    std::vector<std::size_t> face;
    std::uint64_t triangles{};
    while (std::getline(input, line)) {
        ++line_number;
        std::string_view text(line);
        if (line_number == 1 && text.starts_with("\xEF\xBB\xBF")) {
            text.remove_prefix(3);
        }
        text = text.substr(0, text.find('#'));
        const auto record = take_token(text);
        try {
            if (record == "v") {
                limits.check_vertex(records.vertices.size());
                read_coordinates(CoordinateKind::vertex, text, records);
            } else if (record == "vt") {
                read_coordinates(CoordinateKind::texture, text, records);
            } else if (record == "vn") {
                read_coordinates(CoordinateKind::normal, text, records);
            } else if (record == "f") {
                face.clear();
                for (auto token = take_token(text); !token.empty(); token = take_token(text)) {
                    limits.check_face_vertex(face.size());
                    face.push_back(face_vertex(token, records));
                }
                if (face.size() >= 3) {
                    limits.check_triangles(triangles, face.size() - 2);
                }
                geometry::triangulate(face, records.vertices, triangle_sink);
                triangles += face.size() - 2;
            }
        } catch (const FormatError& error) {
            throw FormatError("OBJ line " + std::to_string(line_number) + ": " + error.what(),
                              error.issue, error.violation);
        }
        if (progress) {
            bytes += line.size() + !input.eof();
            progress(total ? std::min(bytes, total) : line_number, total);
        }
    }
    if (!input.eof() || input.bad()) {
        throw std::ios_base::failure("Could not read OBJ input");
    }
    if (progress) {
        const auto processed = total ? total : line_number;
        progress(processed, processed);
    }
    return triangles;
}

} // namespace

void scan_obj(std::istream& input, const ConversionOptions& options, const Progress& progress,
              const TriangleSink& triangle_sink) {
    if (!input) {
        throw std::ios_base::failure("Could not read OBJ input");
    }
    const auto& limits = options.limits;
    const auto total =
        progress || limits.max_input_bytes ? remaining_bytes(*input.rdbuf(), limits) : 0;
    const auto triangles = read_text(input, limits, [&](std::istream& source) {
        return scan_records(source, progress, total, limits, triangle_sink);
    });
    if (options.strict && triangles == 0) {
        throw FormatError("Mesh contains no triangles", MeshIssue::empty);
    }
}

Mesh read_obj_with_options(std::istream& input, const ConversionOptions& options,
                           const Progress& progress) {
    Mesh result;
    scan_obj(input, options, progress,
             [&](const Triangle& triangle) { result.push_back(triangle); });
    return result;
}

Mesh read_obj(std::istream& input, const Progress& progress, const ConversionLimits& limits) {
    return read_obj_with_options(input, ConversionOptions{.limits = limits}, progress);
}

void write_obj(std::ostream& output, const Mesh& mesh, std::string_view name,
               std::optional<double> weld_tolerance) {
    if (!output) {
        throw std::ios_base::failure("Could not write OBJ output");
    }
    geometry::VertexTable vertices(weld_tolerance);
    std::vector<std::array<std::size_t, 3>> faces;
    faces.reserve(mesh.size());
    for (const auto& triangle : mesh) {
        faces.push_back(vertices.add(triangle.vertices));
    }
    std::ostream destination(nullptr);
    destination.imbue(std::locale::classic());
    destination.rdbuf(output.rdbuf());
    destination.precision(std::numeric_limits<float>::max_digits10);
    destination << "o " << safe_name(name) << '\n';
    for (const auto& point : vertices.points()) {
        destination << "v " << point[0] << ' ' << point[1] << ' ' << point[2] << '\n';
    }
    for (const auto& face : faces) {
        destination << "f " << face[0] << ' ' << face[1] << ' ' << face[2] << '\n';
    }
    if (!destination) {
        throw std::ios_base::failure("Could not write OBJ output");
    }
}

} // namespace stl2obj
