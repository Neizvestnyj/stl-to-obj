#pragma once

#include "conversion_limits.h"

#include <iosfwd>

namespace stl2obj {

enum class StlFormat { automatic, ascii, binary };

struct StlDocument {
    MeshDocument mesh;
    StlFormat format{StlFormat::automatic};
};

// The input must support seeking and contain the STL starting at offset zero.
// ASCII progress uses a total of zero until the facet count is known.
StlDocument read_stl(std::istream& input, StlFormat format = StlFormat::automatic,
                     const Progress& progress = {}, const ConversionLimits& limits = {});

void write_stl(std::ostream& output, const MeshDocument& document, StlFormat output_format);

} // namespace stl2obj
