#pragma once

#include "conversion_limits.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

namespace stl2obj {

enum class ConversionError { none, invalid_argument, format, io, cancelled };

struct ConversionResult {
    int code;
    ConversionError error;
    std::string message;
    MeshIssue issue{MeshIssue::none};
    LimitViolation violation{};
};

struct BytesResult {
    ConversionResult status;
    std::string data;
};

struct ConversionOptions {
    bool debug{false};
    std::optional<double> weld_tolerance{1e-4};
    bool strict{false};
    ConversionLimits limits{};

    void validate_welding(bool to_obj) const;
};

// Return zero to allow conversion to continue.
using ProgressCallback = int (*)(int increment, void* context) noexcept;

ConversionResult convert_file(const std::filesystem::path& source,
                              const std::filesystem::path& destination,
                              const ConversionOptions& options, ProgressCallback progress = nullptr,
                              void* context = nullptr);

ConversionResult convert_file(const std::filesystem::path& source,
                              const std::filesystem::path& destination,
                              bool debug,
                              ProgressCallback progress = nullptr, void* context = nullptr);

ConversionResult convert_utf8(const std::string& source, const std::string& destination,
                              bool debug, ProgressCallback progress, void* context);

ConversionResult convert_utf8_with_options(const std::string& source,
                                           const std::string& destination,
                                           ProgressCallback progress, void* context,
                                           const ConversionOptions& options);

ConversionResult transcode_stl_utf8(const std::string& source, const std::string& destination,
                                    const std::string& input_mode,
                                    ProgressCallback progress, void* context);

ConversionResult transcode_stl_utf8_with_options(const std::string& source,
                                                 const std::string& destination,
                                                 const std::string& input_mode,
                                                 ProgressCallback progress, void* context,
                                                 const ConversionOptions& options);

std::string convert_bytes(const char* data, std::size_t length, bool from_obj);

std::string convert_bytes_with_options(const char* data, std::size_t length, bool from_obj,
                                       const ConversionOptions& options);

std::string transcode_stl_bytes(const char* data, std::size_t length, const std::string& mode);

std::string transcode_stl_bytes_with_options(const char* data, std::size_t length,
                                             const std::string& mode,
                                             const ConversionOptions& options);

BytesResult convert_bytes_result(const char* data, std::size_t length, bool from_obj,
                                 const ConversionOptions& options);

BytesResult transcode_stl_bytes_result(const char* data, std::size_t length,
                                       const std::string& mode, const ConversionOptions& options);

bool valid_path_pair(const std::string& source, const std::string& destination, bool transcode);

} // namespace stl2obj
