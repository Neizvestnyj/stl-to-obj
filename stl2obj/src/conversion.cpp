#include "conversion.h"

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

StlDocument read_document(std::istream& input, Direction direction, StlFormat format,
                          const Progress& progress = {}) {
    if (direction == Direction::obj_to_stl) {
        return {read_obj(input, progress), "stl2obj", StlFormat::binary};
    }
    return read_stl(input, format, progress);
}

void write_document(std::ostream& output, const StlDocument& document, Direction direction) {
    switch (direction) {
        case Direction::stl_to_obj:
            write_obj(output, document.triangles, document.name);
            break;
        case Direction::obj_to_stl:
            write_stl(output, document, StlFormat::binary);
            break;
        case Direction::stl_mode:
            write_stl(output, document, document.format == StlFormat::ascii
                ? StlFormat::binary : StlFormat::ascii);
            break;
    }
}

ConversionResult run(const fs::path& source, const fs::path& destination,
                     std::optional<std::string_view> mode, bool debug,
                     ProgressCallback callback, void* context) {
    int failure_code = 1;
    try {
        const auto source_type = extension(source);
        const auto destination_type = extension(destination);
        const bool from_obj = source_type == ".obj";
        const bool transcode = mode.has_value();
        const bool from_stl = source_type == ".stl";
        failure_code = from_obj && !transcode ? -1 : 1;
        if (transcode ? !(from_stl && destination_type == ".stl")
                      : !((from_obj && destination_type == ".stl") ||
                          (from_stl && destination_type == ".obj"))) {
            throw std::invalid_argument(transcode ? "STL mode conversion requires two STL paths"
                                                 : "Expected STL to OBJ or OBJ to STL");
        }

        const auto direction = transcode ? Direction::stl_mode
            : from_obj ? Direction::obj_to_stl : Direction::stl_to_obj;
        const StlFormat format = input_format(mode.value_or("AUTO"));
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
        const auto document = read_document(input, direction, format, progress.for_reading());
        write_output(output_path, [&](std::ostream& output) {
            write_document(output, document, direction);
            progress.finish();
        });
    } catch (const Cancelled&) {
        return {failure_code, ConversionError::cancelled, "Conversion cancelled by progress callback"};
    } catch (const FormatError& error) {
        return {failure_code, ConversionError::format, error.what()};
    } catch (const std::invalid_argument& error) {
        return {failure_code, ConversionError::invalid_argument, error.what()};
    } catch (const std::system_error& error) {
        return {failure_code, ConversionError::io, error.what()};
    }
    if (debug) {
        std::cout << "Conversion complete" << std::endl;
    }
    return {0, ConversionError::none, {}};
}

std::string run_bytes(const char* data, std::size_t length, Direction direction, StlFormat format) {
    try {
        std::istringstream input(std::string(data, length), std::ios::binary);
        input.exceptions(std::ios::badbit);
        const auto document = read_document(input, direction, format);
        std::ostringstream output(std::ios::binary);
        output.exceptions(std::ios::badbit | std::ios::failbit);
        write_document(output, document, direction);
        return std::move(output).str();
    } catch (const FormatError& error) {
        // Cython translates std::invalid_argument to ValueError.
        throw std::invalid_argument(error.what());
    }
}

fs::path utf8_path(const std::string& value) {
    return fs::path(std::u8string(value.begin(), value.end()));
}

} // namespace

ConversionResult convert_file(const fs::path& source, const fs::path& destination, bool debug,
                              ProgressCallback progress, void* context) {
    return run(source, destination, std::nullopt, debug, progress, context);
}

ConversionResult convert_utf8(const std::string& source, const std::string& destination,
                              bool debug, ProgressCallback progress, void* context) {
    return convert_file(utf8_path(source), utf8_path(destination), debug, progress, context);
}

ConversionResult transcode_stl_utf8(const std::string& source, const std::string& destination,
                                    const std::string& input_mode,
                                    ProgressCallback progress, void* context) {
    return run(utf8_path(source), utf8_path(destination), std::string_view(input_mode),
               false, progress, context);
}

std::string convert_bytes(const char* data, std::size_t length, bool from_obj) {
    const auto direction = from_obj ? Direction::obj_to_stl : Direction::stl_to_obj;
    return run_bytes(data, length, direction, StlFormat::automatic);
}

std::string transcode_stl_bytes(const char* data, std::size_t length, const std::string& mode) {
    return run_bytes(data, length, Direction::stl_mode, input_format(mode));
}

} // namespace stl2obj
