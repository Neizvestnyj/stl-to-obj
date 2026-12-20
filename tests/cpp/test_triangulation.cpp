#include "geometry/triangulation.h"

#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using stl2obj::Mesh;
using stl2obj::Point;
using stl2obj::geometry::triangulate;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void check_concave_face() {
    const std::vector<Point> vertices{{0, 0, 0}, {2, 0, 0}, {2, 2, 0}, {1, 1, 0}, {0, 2, 0}};
    Mesh result;
    triangulate({4, 3, 2, 1, 0}, vertices, result);

    check(result.size() == 3, "Expected three triangles from a concave pentagon");
    for (const auto& triangle : result) {
        check(triangle.normal[2] == -1, "Expected the triangles to preserve reverse winding");
    }
}

void check_geometric_error() {
    const std::vector<Point> vertices{{0, 0, 0}, {1, 0, 0}, {2, 0, 0}};
    Mesh result;
    try {
        triangulate({0, 1, 2}, vertices, result);
    } catch (const stl2obj::FormatError& error) {
        check(std::string_view(error.what()) == "degenerate triangle",
              "Expected a geometric error without an OBJ line number");
        return;
    }
    throw std::runtime_error("Triangulation accepted a degenerate triangle");
}

} // namespace

int main() {
    try {
        check_concave_face();
        check_geometric_error();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
