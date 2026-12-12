#pragma once

#include <filesystem>
#include <string>

namespace stl2obj {

enum class ConversionError { none, invalid_argument, format, io, cancelled };

struct ConversionResult {
    int code;
    ConversionError error;
    std::string message;
};

// Return zero to allow conversion to continue.
using ProgressCallback = int (*)(int increment, void* context) noexcept;

ConversionResult convert_file(const std::filesystem::path& source,
                              const std::filesystem::path& destination,
                              bool debug,
                              ProgressCallback progress = nullptr, void* context = nullptr);

ConversionResult convert_utf8(const std::string& source, const std::string& destination,
                              bool debug, ProgressCallback progress, void* context);

ConversionResult transcode_stl_utf8(const std::string& source, const std::string& destination,
                                    const std::string& input_mode,
                                    ProgressCallback progress, void* context);

} // namespace stl2obj
