#include "conversion.h"

#include "obj.h"
#include "output.h"
#include "stl.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace fs = std::filesystem;

namespace stl2obj {
namespace {

enum class Direction { mesh, stl_mode };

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

ConversionResult run(const fs::path& source, const fs::path& destination,
                     Direction direction, std::string_view mode, bool debug,
                     ProgressCallback callback, void* context) {
    int failure_code = 1;
    try {
        const auto source_type = extension(source);
        const auto destination_type = extension(destination);
        const bool from_obj = source_type == ".obj";
        const bool transcode = direction == Direction::stl_mode;
        const bool from_stl = source_type == ".stl";
        failure_code = from_obj && !transcode ? -1 : 1;
        if (transcode ? !(from_stl && destination_type == ".stl")
                      : !((from_obj && destination_type == ".stl") ||
                          (from_stl && destination_type == ".obj"))) {
            throw std::invalid_argument(transcode ? "STL mode conversion requires two STL paths"
                                                 : "Expected STL to OBJ or OBJ to STL");
        }

        const StlFormat format = input_format(mode);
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
        const Progress reading = progress.for_reading();

        if (from_obj) {
            const StlDocument stl{read_obj(input, reading), "stl2obj", StlFormat::binary};
            write_output(output_path, [&](std::ostream& output) {
                write_stl(output, stl, StlFormat::binary);
                progress.finish();
            });
        } else {
            const StlDocument stl = read_stl(input, format, reading);
            write_output(output_path, [&](std::ostream& output) {
                if (transcode) {
                    const auto output_format = stl.format == StlFormat::ascii
                        ? StlFormat::binary : StlFormat::ascii;
                    write_stl(output, stl, output_format);
                } else {
                    write_obj(output, stl.triangles, stl.name);
                }
                progress.finish();
            });
        }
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

fs::path utf8_path(const std::string& value) {
    return fs::path(std::u8string(value.begin(), value.end()));
}

} // namespace

ConversionResult convert_file(const fs::path& source, const fs::path& destination, bool debug,
                              ProgressCallback progress, void* context) {
    return run(source, destination, Direction::mesh, "AUTO", debug, progress, context);
}

ConversionResult convert_utf8(const std::string& source, const std::string& destination,
                              bool debug, ProgressCallback progress, void* context) {
    return convert_file(utf8_path(source), utf8_path(destination), debug, progress, context);
}

ConversionResult transcode_stl_utf8(const std::string& source, const std::string& destination,
                                    const std::string& input_mode,
                                    ProgressCallback progress, void* context) {
    return run(utf8_path(source), utf8_path(destination), Direction::stl_mode, input_mode,
               false, progress, context);
}

} // namespace stl2obj
