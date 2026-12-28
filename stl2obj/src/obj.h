#pragma once

#include "conversion_limits.h"

#include <iosfwd>
#include <optional>
#include <string_view>

namespace stl2obj {

Mesh read_obj(std::istream& input, const Progress& progress = {},
              const ConversionLimits& limits = {});
void write_obj(std::ostream& output, const Mesh& mesh, std::string_view name,
               std::optional<double> weld_tolerance = 1e-4);

} // namespace stl2obj
