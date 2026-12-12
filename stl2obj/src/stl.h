#pragma once

#include "mesh.h"

#include <iosfwd>
#include <string>

namespace stl2obj {

enum class StlFormat { automatic, ascii, binary };

struct StlDocument {
    Mesh triangles;
    std::string name;
    StlFormat format{StlFormat::automatic};
};

// The input must support seeking and contain the STL starting at offset zero.
// ASCII progress uses a total of zero until the facet count is known.
StlDocument read_stl(std::istream& input, StlFormat format = StlFormat::automatic,
                     const Progress& progress = {});

void write_stl(std::ostream& output, const StlDocument& document, StlFormat output_format);

} // namespace stl2obj
