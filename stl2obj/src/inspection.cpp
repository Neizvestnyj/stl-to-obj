#include "inspection.h"

#include "geometry/predicates.h"
#include "obj.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace stl2obj {
namespace {

InspectionResult inspect(std::istream& input, std::uint64_t length, MeshFormat format,
                         const ConversionOptions& options) {
    InspectionResult result;
    result.file_size = length;
    const TriangleSink add = [&](const Triangle& triangle) { result.stats.add(triangle); };
    if (format == MeshFormat::obj) {
        scan_obj(input, options, {}, add);
    } else {
        scan_stl(
            input, StlFormat::automatic, options, {},
            [&](std::string_view, StlFormat encoding) { result.encoding = encoding; }, add);
    }
    return result;
}

ConversionResult invalid_mesh(const FormatError& error) {
    return {1, ConversionError::format, error.what(), error.issue, error.violation};
}

} // namespace

void MeshStats::add(const Triangle& triangle) {
    if (triangles == 0) {
        minimum = maximum = triangle.vertices.front();
    }
    for (const auto& vertex : triangle.vertices) {
        for (std::size_t axis = 0; axis < vertex.size(); ++axis) {
            minimum[axis] = std::min(minimum[axis], vertex[axis]);
            maximum[axis] = std::max(maximum[axis], vertex[axis]);
        }
    }
    ++triangles;
}

Dimensions MeshStats::dimensions() const {
    return geometry::offset(maximum, minimum);
}

InspectionResult inspect_mesh_file(const std::filesystem::path& source, MeshFormat format,
                                   const ConversionOptions& options) {
    try {
        if (source.empty() || source.native().find(std::filesystem::path::value_type{}) !=
                                  std::filesystem::path::string_type::npos) {
            return {{1, ConversionError::invalid_argument,
                     "File path is empty or contains a NUL character"}};
        }
        if (!std::filesystem::is_regular_file(source)) {
            return {{1, ConversionError::io, "Input is not a regular file"}};
        }
        std::ifstream input(source, std::ios::binary);
        if (!input) {
            return {{1, ConversionError::io, "Cannot open input file for reading"}};
        }
        input.exceptions(std::ios::badbit);
        input.seekg(0, std::ios::end);
        const std::streamoff length = input.tellg();
        if (length < 0 || !input.seekg(0)) {
            return {{1, ConversionError::io, "Could not seek in mesh input"}};
        }
        const auto size = static_cast<std::uint64_t>(length);
        options.limits.check_input(size);
        return inspect(input, size, format, options);
    } catch (const FormatError& error) {
        return {invalid_mesh(error)};
    } catch (const std::system_error& error) {
        return {{1, ConversionError::io, error.what()}};
    }
}

InspectionResult inspect_mesh_utf8(const std::string& source, MeshFormat format,
                                   const ConversionOptions& options) {
    return inspect_mesh_file(std::filesystem::path(std::u8string(source.begin(), source.end())),
                             format, options);
}

InspectionResult inspect_mesh_bytes(const char* data, std::size_t length, MeshFormat format,
                                    const ConversionOptions& options) {
    try {
        options.limits.check_input(length);
        std::istringstream input(std::string(data, length), std::ios::binary);
        input.exceptions(std::ios::badbit);
        return inspect(input, length, format, options);
    } catch (const FormatError& error) {
        return {invalid_mesh(error)};
    } catch (const std::system_error& error) {
        return {{1, ConversionError::io, error.what()}};
    }
}

} // namespace stl2obj
