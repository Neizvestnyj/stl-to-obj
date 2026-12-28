#include "conversion.h"

#include "geometry/predicates.h"
#include "geometry/welding.h"
#include "obj.h"
#include "output.h"
#include "stl.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace fs = std::filesystem;

namespace stl2obj {
namespace {

enum class Direction { stl_to_obj, obj_to_stl, stl_mode };

struct ReadResult {
    MeshDocument mesh;
    std::optional<StlFormat> input_encoding;
};

class Cancelled {};

class ProgressReporter {
public:
    ProgressReporter(ProgressCallback callback, void* context)
        : callback_(callback), context_(context) {}

    Progress for_reading() {
        if (!callback_) {
            return {};
        }
        return [this](std::size_t done, std::size_t total) {
            constexpr int reading_limit = 90;
            const int percent = total
                ? static_cast<int>(static_cast<long double>(std::min(done, total)) / total * reading_limit)
                : static_cast<int>(std::min(done, std::size_t{reading_limit - 1}));
            report(std::max(1, percent));
        };
    }

    void finish() {
        if (callback_) {
            report(100);
        }
    }

private:
    void report(int percent) {
        while (previous_ < percent) {
            if (callback_(1, context_) != 0) {
                throw Cancelled{};
            }
            ++previous_;
        }
    }

    ProgressCallback callback_;
    void* context_;
    int previous_{};
};

std::string extension(const fs::path& path) {
    const auto value = path.extension().u8string();
    std::string lower;
    for (char8_t character : value) {
        if (character >= u8'A' && character <= u8'Z') {
            character += u8'a' - u8'A';
        }
        lower.push_back(static_cast<char>(character));
    }
    return lower;
}

std::optional<Direction> path_direction(std::string_view source_type,
                                        std::string_view destination_type, bool transcode) {
    if (transcode) {
        if (source_type == ".stl" && destination_type == ".stl") {
            return Direction::stl_mode;
        }
    } else {
        if (source_type == ".stl" && destination_type == ".obj") {
            return Direction::stl_to_obj;
        }
        if (source_type == ".obj" && destination_type == ".stl") {
            return Direction::obj_to_stl;
        }
    }
    return std::nullopt;
}

fs::path absolute_file_path(const fs::path& path) {
    if (path.empty() || path.native().find(fs::path::value_type{}) != fs::path::string_type::npos) {
        throw std::invalid_argument("File path is empty or contains a NUL character");
    }
    return fs::absolute(path);
}

StlFormat input_format(std::string_view mode) {
    if (mode == "AUTO") {
        return StlFormat::automatic;
    }
    if (mode == "ASCII") {
        return StlFormat::ascii;
    }
    if (mode == "BIN") {
        return StlFormat::binary;
    }
    throw std::invalid_argument("STL input mode must be AUTO, ASCII, or BIN");
}

ReadResult read_document(std::istream& input, Direction direction, StlFormat format,
                         const ConversionOptions& options, const Progress& progress = {}) {
    ReadResult result;
    if (direction == Direction::obj_to_stl) {
        result.mesh = {read_obj(input, progress, options.limits), "stl2obj"};
    } else {
        auto document = read_stl(input, format, progress, options.limits);
        result = {std::move(document.mesh), document.format};
    }
    if (options.strict && result.mesh.triangles.empty()) {
        throw FormatError("Mesh contains no triangles", MeshIssue::empty);
    }
    // OBJ triangulation already rejects zero-area faces in both modes.
    if (options.strict && direction != Direction::obj_to_stl) {
        for (const auto& triangle : result.mesh.triangles) {
            const auto& [a, b, c] = triangle.vertices;
            if (geometry::triangle_normal(a, b, c) == geometry::Vector{}) {
                throw FormatError("Mesh contains a degenerate triangle", MeshIssue::degenerate);
            }
        }
    }
    return result;
}

void write_document(std::ostream& output, const ReadResult& document, Direction direction,
                    const ConversionOptions& options) {
    switch (direction) {
        case Direction::stl_to_obj:
            write_obj(output, document.mesh.triangles, document.mesh.name, options.weld_tolerance);
            break;
        case Direction::obj_to_stl:
            write_stl(output, document.mesh, StlFormat::binary);
            break;
        case Direction::stl_mode:
            write_stl(output, document.mesh,
                      document.input_encoding == StlFormat::ascii ? StlFormat::binary
                                                                  : StlFormat::ascii);
            break;
    }
}

void report_success(const ConversionOptions& options) {
    if (options.debug) {
        std::cout << "Conversion complete" << std::endl;
    }
}

ConversionResult run(const fs::path& source, const fs::path& destination,
                     std::optional<std::string_view> mode, const ConversionOptions& options,
                     ProgressCallback callback, void* context) {
    int failure_code = 1;
    try {
        const auto source_type = extension(source);
        const auto destination_type = extension(destination);
        const bool transcode = mode.has_value();
        failure_code = source_type == ".obj" && !transcode ? -1 : 1;
        const auto direction = path_direction(source_type, destination_type, transcode);
        if (!direction) {
            throw std::invalid_argument(transcode ? "STL mode conversion requires two STL paths"
                                                 : "Expected STL to OBJ or OBJ to STL");
        }

        const StlFormat format = input_format(mode.value_or("AUTO"));
        options.validate_welding(*direction == Direction::stl_to_obj);
        const fs::path input_path = absolute_file_path(source);
        const fs::path output_path = absolute_file_path(destination);
        if (!fs::is_regular_file(input_path)) {
            return {failure_code, ConversionError::io, "Input is not a regular file"};
        }
        if (fs::exists(output_path) && fs::equivalent(input_path, output_path)) {
            throw std::invalid_argument("Input and output refer to the same file");
        }

        std::ifstream input(input_path, std::ios::binary);
        if (!input) {
            return {failure_code, ConversionError::io, "Cannot open input file for reading"};
        }
        input.exceptions(std::ios::badbit);
        ProgressReporter progress(callback, context);
        const auto document =
            read_document(input, *direction, format, options, progress.for_reading());
        write_output(output_path, [&](std::ostream& output) {
            write_document(output, document, *direction, options);
            progress.finish();
        });
    } catch (const Cancelled&) {
        return {failure_code, ConversionError::cancelled, "Conversion cancelled by progress callback"};
    } catch (const FormatError& error) {
        return {failure_code, ConversionError::format, error.what(), error.issue, error.violation};
    } catch (const std::invalid_argument& error) {
        return {failure_code, ConversionError::invalid_argument, error.what()};
    } catch (const std::system_error& error) {
        return {failure_code, ConversionError::io, error.what()};
    }
    report_success(options);
    return {0, ConversionError::none, {}};
}

BytesResult run_bytes(const char* data, std::size_t length, Direction direction, StlFormat format,
                      const ConversionOptions& options) {
    try {
        options.validate_welding(direction == Direction::stl_to_obj);
        options.limits.check_input(length);
        std::istringstream input(std::string(data, length), std::ios::binary);
        input.exceptions(std::ios::badbit);
        const auto document = read_document(input, direction, format, options);
        std::ostringstream output(std::ios::binary);
        output.exceptions(std::ios::badbit | std::ios::failbit);
        write_document(output, document, direction, options);
        auto result = std::move(output).str();
        report_success(options);
        return {{0, ConversionError::none, {}}, std::move(result)};
    } catch (const FormatError& error) {
        const int code = direction == Direction::obj_to_stl ? -1 : 1;
        return {{code, ConversionError::format, error.what(), error.issue, error.violation}, {}};
    }
}

std::string unwrap_bytes(BytesResult result) {
    if (result.status.error != ConversionError::none) {
        throw std::invalid_argument(result.status.message);
    }
    return std::move(result.data);
}

fs::path utf8_path(const std::string& value) {
    return fs::path(std::u8string(value.begin(), value.end()));
}

} // namespace

void ConversionOptions::validate_welding(bool to_obj) const {
    geometry::validate_weld_tolerance(weld_tolerance);
    if (!to_obj && weld_tolerance != ConversionOptions{}.weld_tolerance) {
        throw std::invalid_argument("weld_tolerance can only be changed for STL to OBJ");
    }
}

bool valid_path_pair(const std::string& source, const std::string& destination, bool transcode) {
    return path_direction(extension(utf8_path(source)), extension(utf8_path(destination)),
                          transcode)
        .has_value();
}

ConversionResult convert_file(const fs::path& source, const fs::path& destination,
                              const ConversionOptions& options, ProgressCallback progress,
                              void* context) {
    return run(source, destination, std::nullopt, options, progress, context);
}

ConversionResult convert_file(const fs::path& source, const fs::path& destination, bool debug,
                              ProgressCallback progress, void* context) {
    return convert_file(source, destination, ConversionOptions{debug}, progress, context);
}

ConversionResult convert_utf8(const std::string& source, const std::string& destination,
                              bool debug, ProgressCallback progress, void* context) {
    return convert_utf8_with_options(source, destination, progress, context,
                                     ConversionOptions{debug});
}

ConversionResult convert_utf8_with_options(const std::string& source,
                                           const std::string& destination,
                                           ProgressCallback progress, void* context,
                                           const ConversionOptions& options) {
    return convert_file(utf8_path(source), utf8_path(destination), options, progress, context);
}

ConversionResult transcode_stl_utf8(const std::string& source, const std::string& destination,
                                    const std::string& input_mode,
                                    ProgressCallback progress, void* context) {
    return transcode_stl_utf8_with_options(source, destination, input_mode, progress, context, {});
}

ConversionResult transcode_stl_utf8_with_options(const std::string& source,
                                                 const std::string& destination,
                                                 const std::string& input_mode,
                                                 ProgressCallback progress, void* context,
                                                 const ConversionOptions& options) {
    return run(utf8_path(source), utf8_path(destination), std::string_view(input_mode), options,
               progress, context);
}

std::string convert_bytes(const char* data, std::size_t length, bool from_obj) {
    return convert_bytes_with_options(data, length, from_obj, {});
}

std::string convert_bytes_with_options(const char* data, std::size_t length, bool from_obj,
                                       const ConversionOptions& options) {
    return unwrap_bytes(convert_bytes_result(data, length, from_obj, options));
}

BytesResult convert_bytes_result(const char* data, std::size_t length, bool from_obj,
                                 const ConversionOptions& options) {
    const auto direction = from_obj ? Direction::obj_to_stl : Direction::stl_to_obj;
    return run_bytes(data, length, direction, StlFormat::automatic, options);
}

std::string transcode_stl_bytes(const char* data, std::size_t length, const std::string& mode) {
    return transcode_stl_bytes_with_options(data, length, mode, {});
}

std::string transcode_stl_bytes_with_options(const char* data, std::size_t length,
                                             const std::string& mode,
                                             const ConversionOptions& options) {
    return unwrap_bytes(transcode_stl_bytes_result(data, length, mode, options));
}

BytesResult transcode_stl_bytes_result(const char* data, std::size_t length,
                                       const std::string& mode, const ConversionOptions& options) {
    return run_bytes(data, length, Direction::stl_mode, input_format(mode), options);
}

} // namespace stl2obj
