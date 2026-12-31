#include "stl.h"
#include "conversion.h"
#include "geometry/predicates.h"
#include "number.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iomanip>
#include <istream>
#include <limits>
#include <locale>
#include <ostream>
#include <string_view>
#include <utility>

namespace stl2obj {
namespace {

constexpr std::size_t binary_name_size = 80;
constexpr std::size_t binary_header_size = binary_name_size + 4;
constexpr std::size_t binary_facet_size = 50;

static_assert(sizeof(float) == sizeof(std::uint32_t) && std::numeric_limits<float>::is_iec559,
              "Binary STL requires IEEE 754 single-precision floats");

std::string display_name(std::string_view header) {
    std::string name;
    name.reserve(header.size());
    for (const unsigned char byte : header) {
        name.push_back(byte >= 32 && byte <= 126 ? static_cast<char>(byte) : ' ');
    }
    const auto first = name.find_first_not_of(' ');
    if (first == std::string::npos) {
        return "mesh";
    }
    return name.substr(first, name.find_last_not_of(' ') - first + 1);
}

float finite_coordinate(float coordinate) {
    if (!std::isfinite(coordinate)) {
        throw FormatError("STL facet contains a nonfinite coordinate");
    }
    return coordinate;
}

std::uint32_t read_u32(const unsigned char* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) |
           (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

void write_u32(unsigned char* bytes, std::uint32_t value) {
    for (unsigned int index = 0; index < 4; ++index) {
        bytes[index] = static_cast<unsigned char>(value >> (8 * index));
    }
}

template <std::size_t Size>
void read_bytes(std::istream& input, std::array<unsigned char, Size>& bytes) {
    if (!input.read(reinterpret_cast<char*>(bytes.data()), Size)) {
        throw FormatError("Incomplete binary STL record");
    }
}

template <std::size_t Size>
void write_bytes(std::ostream& output, const std::array<unsigned char, Size>& bytes) {
    if (!output.write(reinterpret_cast<const char*>(bytes.data()), Size)) {
        throw std::ios_base::failure("Could not write STL output");
    }
}

Point read_binary_point(const unsigned char*& bytes) {
    Point point;
    for (float& coordinate : point) {
        coordinate = finite_coordinate(std::bit_cast<float>(read_u32(bytes)));
        bytes += 4;
    }
    return point;
}

using BinaryCountSink = std::function<void(std::uint32_t)>;

void scan_binary(std::istream& input, std::uint32_t count, const Progress& progress,
                 const TriangleSink& triangle_sink, const BinaryCountSink& binary_count_sink) {
    if (progress) {
        progress(0, count);
    }
    if (binary_count_sink) {
        binary_count_sink(count);
    }
    for (std::size_t index = 0; index < count; ++index) {
        std::array<unsigned char, binary_facet_size> bytes;
        read_bytes(input, bytes);
        const unsigned char* field = bytes.data();
        Triangle triangle;
        triangle.normal = read_binary_point(field);
        for (auto& vertex : triangle.vertices) {
            vertex = read_binary_point(field);
        }
        triangle.attribute = static_cast<std::uint16_t>(field[0] | (field[1] << 8));
        triangle_sink(triangle);
        if (progress) {
            progress(index + 1, count);
        }
    }
}

void expect(std::istream& input, std::string_view expected) {
    std::string token;
    if (!(input >> token) || token != expected) {
        throw FormatError("Expected '" + std::string(expected) + "' in ASCII STL");
    }
}

float read_ascii_coordinate(std::istream& input) {
    std::string token;
    if (!(input >> token)) {
        throw FormatError("Missing coordinate in ASCII STL");
    }

    float coordinate = 0;
    if (!parse_coordinate(token, coordinate)) {
        throw FormatError("Invalid coordinate in ASCII STL");
    }
    return coordinate;
}

Point read_ascii_point(std::istream& input) {
    Point point;
    for (float& coordinate : point) {
        coordinate = read_ascii_coordinate(input);
    }
    return point;
}

Triangle read_ascii_facet(std::istream& input) {
    Triangle triangle;
    expect(input, "normal");
    triangle.normal = read_ascii_point(input);
    expect(input, "outer");
    expect(input, "loop");
    for (auto& vertex : triangle.vertices) {
        expect(input, "vertex");
        vertex = read_ascii_point(input);
    }
    expect(input, "endloop");
    expect(input, "endfacet");
    return triangle;
}

std::string read_name_line(std::istream& input) {
    std::string line;
    std::getline(input, line);
    if (std::ranges::any_of(line, [](unsigned char character) {
            return character != '\t' && character != '\r' && (character < 32 || character > 126);
        })) {
        throw FormatError("Invalid byte in ASCII STL solid name");
    }
    return line;
}

std::size_t scan_ascii(std::istream& input, const Progress& progress,
                       const ConversionLimits& limits, const SolidSink& solid_sink,
                       const TriangleSink& triangle_sink) {
    expect(input, "solid");
    auto name = read_name_line(input);
    if (solid_sink) {
        solid_sink(display_name(name), StlFormat::ascii);
    }
    if (progress) {
        progress(0, 0);
    }

    std::size_t triangles{};
    for (;;) {
        std::string token;
        while (input >> token && token == "facet") {
            limits.check_facets(triangles, 1);
            triangle_sink(read_ascii_facet(input));
            ++triangles;
            if (progress) {
                progress(triangles, 0);
            }
        }
        if (token != "endsolid") {
            throw FormatError("Expected 'facet' or 'endsolid' in ASCII STL");
        }
        read_name_line(input);
        if (!(input >> token)) {
            if (!input.eof() || input.bad()) {
                throw FormatError("Could not read ASCII STL input");
            }
            break;
        }
        if (token != "solid") {
            throw FormatError("Expected another 'solid' or end of ASCII STL input");
        }
        name = read_name_line(input);
        if (solid_sink) {
            solid_sink(display_name(name), StlFormat::ascii);
        }
    }

    if (progress && triangles != 0) {
        progress(triangles, triangles);
    }
    return triangles;
}

void write_binary_point(unsigned char*& bytes, const Point& point) {
    for (const float coordinate : point) {
        write_u32(bytes, std::bit_cast<std::uint32_t>(finite_coordinate(coordinate)));
        bytes += 4;
    }
}

void write_binary(std::ostream& output, const MeshDocument& document, const std::string& name) {
    if (document.triangles.size() > std::numeric_limits<std::uint32_t>::max()) {
        throw FormatError("Too many facets for a binary STL");
    }

    std::array<unsigned char, binary_header_size> header{};
    std::copy_n(name.begin(), std::min(name.size(), binary_name_size), header.begin());
    write_u32(header.data() + binary_name_size, static_cast<std::uint32_t>(document.triangles.size()));
    write_bytes(output, header);

    for (const auto& triangle : document.triangles) {
        std::array<unsigned char, binary_facet_size> bytes;
        unsigned char* field = bytes.data();
        write_binary_point(field, triangle.normal);
        for (const auto& vertex : triangle.vertices) {
            write_binary_point(field, vertex);
        }
        field[0] = static_cast<unsigned char>(triangle.attribute);
        field[1] = static_cast<unsigned char>(triangle.attribute >> 8);
        write_bytes(output, bytes);
    }
}

void write_ascii_point(std::ostream& output, const Point& point) {
    for (const float coordinate : point) {
        output << ' ' << finite_coordinate(coordinate);
    }
    output << '\n';
}

void write_ascii(std::ostream& output, const MeshDocument& document, const std::string& name) {
    output << std::setprecision(std::numeric_limits<float>::max_digits10);
    output << "solid " << name << '\n';
    for (const auto& triangle : document.triangles) {
        output << "  facet normal";
        write_ascii_point(output, triangle.normal);
        output << "    outer loop\n";
        for (const auto& vertex : triangle.vertices) {
            output << "      vertex";
            write_ascii_point(output, vertex);
        }
        output << "    endloop\n  endfacet\n";
        if (!output) {
            throw std::ios_base::failure("Could not write STL output");
        }
    }
    output << "endsolid " << name << '\n';
}

std::size_t scan_stl_records(std::istream& input, StlFormat format, const ConversionLimits& limits,
                             const Progress& progress, const SolidSink& solid_sink,
                             const TriangleSink& triangle_sink,
                             const BinaryCountSink& binary_count_sink) {
    if (format != StlFormat::automatic && format != StlFormat::ascii && format != StlFormat::binary) {
        throw FormatError("Choose automatic, ASCII, or binary for STL input");
    }
    if (!input) {
        throw FormatError("Could not read STL input");
    }
    std::istream source(nullptr);
    source.imbue(std::locale::classic());
    source.rdbuf(input.rdbuf());
    source.seekg(0, std::ios::end);
    const std::streamoff size = source.tellg();
    if (size < 0 || !source.seekg(0)) {
        throw FormatError("Could not seek in STL input");
    }
    limits.check_input(static_cast<std::uint64_t>(size));

    std::array<unsigned char, binary_header_size> header;
    if (size >= static_cast<std::streamoff>(binary_header_size) &&
        source.read(reinterpret_cast<char*>(header.data()), header.size())) {
        const auto count = read_u32(header.data() + binary_name_size);
        const auto expected_size = binary_header_size + std::uint64_t{binary_facet_size} * count;
        if (static_cast<std::uint64_t>(size) == expected_size) {
            if (format == StlFormat::ascii) {
                throw FormatError("Expected ASCII STL and found a binary STL header");
            }
            limits.check_facets(0, count);
            if (solid_sink) {
                const auto* name = reinterpret_cast<const char*>(header.data());
                const auto* end = std::find(name, name + binary_name_size, '\0');
                solid_sink(display_name({name, static_cast<std::size_t>(end - name)}),
                           StlFormat::binary);
            }
            scan_binary(source, count, progress, triangle_sink, binary_count_sink);
            if (limits.max_input_bytes) {
                source.seekg(0, std::ios::end);
                const std::streamoff final_size = source.tellg();
                if (final_size < 0) {
                    throw FormatError("Could not seek in STL input");
                }
                limits.check_input(static_cast<std::uint64_t>(final_size));
            }
            return count;
        }
    } else if (source.bad()) {
        throw FormatError("Could not read STL input");
    }

    if (format == StlFormat::binary) {
        throw FormatError("Binary STL size does not match its header");
    }
    // Text-mode file buffers can translate CRLF after measuring the byte size.
    source.clear();
    if (!source.seekg(0)) {
        throw FormatError("Could not seek in STL input");
    }
    // The header probe was rewound, so start the text byte budget at zero.
    return read_text(source, limits, [&](std::istream& text) {
        return scan_ascii(text, progress, limits, solid_sink, triangle_sink);
    });
}

void scan_stl_input(std::istream& input, StlFormat format, const ConversionOptions& options,
                    const Progress& progress, const SolidSink& solid_sink,
                    const TriangleSink& triangle_sink, const BinaryCountSink& binary_count_sink) {
    if (!options.strict) {
        scan_stl_records(input, format, options.limits, progress, solid_sink, triangle_sink,
                         binary_count_sink);
        return;
    }

    // Report syntax, budget, or cancellation failures before strict validation failures.
    bool degenerate{};
    const auto triangles = scan_stl_records(
        input, format, options.limits, progress, solid_sink,
        [&](const Triangle& triangle) {
            if (!degenerate) {
                const auto& [a, b, c] = triangle.vertices;
                degenerate = geometry::triangle_normal(a, b, c) == geometry::Vector{};
            }
            triangle_sink(triangle);
        },
        binary_count_sink);
    if (triangles == 0) {
        throw FormatError("Mesh contains no triangles", MeshIssue::empty);
    }
    if (degenerate) {
        throw FormatError("Mesh contains a degenerate triangle", MeshIssue::degenerate);
    }
}

} // namespace

void scan_stl(std::istream& input, StlFormat format, const ConversionOptions& options,
              const Progress& progress, const SolidSink& solid_sink,
              const TriangleSink& triangle_sink) {
    scan_stl_input(input, format, options, progress, solid_sink, triangle_sink, {});
}

StlDocument read_stl_with_options(std::istream& input, StlFormat format,
                                  const ConversionOptions& options, const Progress& progress) {
    StlDocument document;
    scan_stl_input(
        input, format, options, progress,
        [&](std::string_view name, StlFormat encoding) {
            if (document.format == StlFormat::automatic) {
                document.mesh.name = name;
                document.format = encoding;
            }
        },
        [&](const Triangle& triangle) { document.mesh.triangles.push_back(triangle); },
        [&](std::uint32_t count) {
            if (std::cmp_greater(count, document.mesh.triangles.max_size())) {
                throw FormatError("Binary STL contains too many facets");
            }
            document.mesh.triangles.reserve(count);
        });
    return document;
}

StlDocument read_stl(std::istream& input, StlFormat format, const Progress& progress,
                     const ConversionLimits& limits) {
    return read_stl_with_options(input, format, ConversionOptions{.limits = limits}, progress);
}

void write_stl(std::ostream& output, const MeshDocument& document, StlFormat output_format) {
    if (!output) {
        throw std::ios_base::failure("Could not write STL output");
    }
    std::ostream destination(nullptr);
    destination.imbue(std::locale::classic());
    destination.rdbuf(output.rdbuf());

    switch (output_format) {
        case StlFormat::ascii:
            write_ascii(destination, document, display_name(document.name));
            break;
        case StlFormat::binary:
            write_binary(destination, document, display_name(document.name));
            break;
        default:
            throw FormatError("Choose ASCII or binary for STL output");
    }

    if (!destination) {
        throw std::ios_base::failure("Could not write STL output");
    }
}

} // namespace stl2obj
