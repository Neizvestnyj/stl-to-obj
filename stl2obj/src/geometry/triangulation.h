#pragma once

#include "../mesh.h"

#include <cstddef>
#include <vector>

namespace stl2obj::geometry {

void triangulate(const std::vector<std::size_t>& face, const std::vector<Point>& vertices,
                 Mesh& result);
void triangulate(const std::vector<std::size_t>& face, const std::vector<Point>& vertices,
                 const TriangleSink& triangle_sink);

} // namespace stl2obj::geometry
