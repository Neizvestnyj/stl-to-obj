#pragma once

#include "mesh.h"

#include <iosfwd>
#include <string_view>

namespace stl2obj {

Mesh read_obj(std::istream& input, const Progress& progress = {});
void write_obj(std::ostream& output, const Mesh& mesh, std::string_view name);

} // namespace stl2obj
