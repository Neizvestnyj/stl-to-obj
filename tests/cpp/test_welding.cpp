#include "geometry/welding.h"

#include <array>
#include <cstddef>
#include <iostream>
#include <stdexcept>

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void check_repeated_triangle() {
    const std::array<stl2obj::Point, 3> triangle{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}};
    const std::array<std::size_t, 3> expected{1, 2, 3};
    stl2obj::geometry::VertexTable table;
    check(table.add(triangle) == expected, "Expected consecutive one-based vertex indices");
    check(table.add(triangle) == expected, "Expected repeated vertices to reuse their indices");
    check(table.points().size() == 3, "Expected three stored positions");
    for (std::size_t i = 0; i < triangle.size(); ++i) {
        check(table.points()[i] == triangle[i], "Expected insertion order for stored positions");
    }
}

} // namespace

int main() {
    try {
        check_repeated_triangle();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
