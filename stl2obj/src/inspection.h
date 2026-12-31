#pragma once

#include "conversion.h"
#include "stl.h"

#include <array>

namespace stl2obj {

enum class MeshFormat { stl, obj };

using Dimensions = std::array<double, 3>;

struct MeshStats {
    std::uint64_t triangles{};
    Point minimum{};
    Point maximum{};

    void add(const Triangle& triangle);
    Dimensions dimensions() const;
};

struct InspectionResult {
    ConversionResult status{};
    StlFormat encoding{StlFormat::automatic};
    std::uint64_t file_size{};
    MeshStats stats{};
};

InspectionResult inspect_mesh_file(const std::filesystem::path& source, MeshFormat format,
                                   const ConversionOptions& options = {});
InspectionResult inspect_mesh_utf8(const std::string& source, MeshFormat format,
                                   const ConversionOptions& options);
InspectionResult inspect_mesh_bytes(const char* data, std::size_t length, MeshFormat format,
                                    const ConversionOptions& options = {});

} // namespace stl2obj
