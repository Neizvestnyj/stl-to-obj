#pragma once

#include "conversion_limits.h"

#include <iosfwd>
#include <string_view>

namespace stl2obj {

enum class StlFormat { automatic, ascii, binary };

struct ConversionOptions;

struct StlDocument {
    MeshDocument mesh;
    StlFormat format{StlFormat::automatic};
};

// The input must support seeking and contain the STL starting at offset zero.
// ASCII progress uses a total of zero until the facet count is known.
// The solid name view is valid only for the duration of the callback.
using SolidSink = std::function<void(std::string_view, StlFormat)>;
void scan_stl(std::istream& input, StlFormat format, const ConversionOptions& options,
              const Progress& progress, const SolidSink& solid_sink,
              const TriangleSink& triangle_sink);

StlDocument read_stl(std::istream& input, StlFormat format = StlFormat::automatic,
                     const Progress& progress = {}, const ConversionLimits& limits = {});
StlDocument read_stl_with_options(std::istream& input, StlFormat format,
                                  const ConversionOptions& options, const Progress& progress);

void write_stl(std::ostream& output, const MeshDocument& document, StlFormat output_format);

} // namespace stl2obj
