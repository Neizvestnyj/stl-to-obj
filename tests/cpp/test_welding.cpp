#include "geometry/welding.h"

#include <array>
#include <cstddef>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>

namespace {

using stl2obj::geometry::VertexTable;
using Corners = std::array<stl2obj::Point, 3>;
using Indices = std::array<std::size_t, 3>;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void check_repeated_triangle() {
    const Corners triangle{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}};
    const Indices expected{1, 2, 3};
    VertexTable table;
    check(table.add(triangle) == expected, "Expected consecutive one-based vertex indices");
    check(table.add(triangle) == expected, "Expected repeated vertices to reuse their indices");
    check(table.points().size() == 3, "Expected three stored positions");
    for (std::size_t i = 0; i < triangle.size(); ++i) {
        check(table.points()[i] == triangle[i], "Expected insertion order for stored positions");
    }
}

void check_distance() {
    const Corners original{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}};
    VertexTable table(0.125);
    table.add(original);
    const Corners shifted{{{0, 0, 0.125f}, {1.125f, 0.125f, 0}, {0, 1, 0.126f}}};
    check(table.add(shifted) == Indices{1, 4, 5}, "Expected inclusive Euclidean tolerance");
    check(table.points()[0] == original[0] && table.points()[3] == shifted[1] &&
              table.points()[4] == shifted[2],
          "Only the corner on the tolerance boundary should move");

    VertexTable neighbours;
    auto triangle = original;
    triangle[0][0] = -0.00004f;
    neighbours.add(triangle);
    triangle[0][0] = 0.00004f;
    check(neighbours.add(triangle) == Indices{1, 2, 3}, "Expected lookup across the origin");
    check(neighbours.points()[0][0] == -0.00004f, "Expected first position across cells");
}

void check_winding() {
    for (const float y : {0.f, -0.05f}) {
        VertexTable table(0.125);
        table.add({{{0, y, 0}, {2, 0, 0}, {0, 2, 0}}});
        const Corners triangle{{{0, 0.05f, 0}, {1, 0, 0}, {-1, 0, 0}}};
        check(table.add(triangle) == Indices{4, 5, 6}, "Weld would collapse or reverse face");
        check(table.points()[3] == triangle[0], "Expected original apex to preserve winding");
    }

    VertexTable huge(std::numeric_limits<double>::max());
    huge.add({{{0, 0, 0}, {2, 0, 0}, {0, 2, 0}}});
    const Corners close{{{0, 0, 0.01f}, {0.01f, 0, 0}, {0, 0.01f, 0}}};
    const auto face = huge.add(close);
    check(face[0] != face[1] && face[0] != face[2] && face[1] != face[2],
          "Large tolerance must not merge distinct corners of a face");
}

void check_exact_and_disabled() {
    const Corners triangle{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}};
    for (const double tolerance : {0., 1e-300}) {
        VertexTable table(tolerance);
        table.add(triangle);
        auto shifted = triangle;
        shifted[0][0] = -0.f;
        shifted[1][2] = std::numeric_limits<float>::denorm_min();
        check(table.add(shifted) == Indices{1, 4, 3}, "Only equal positions should be reused");
        check(table.points()[3] == shifted[1], "Expected smallest nonzero float displacement");
    }

    VertexTable disabled(std::nullopt);
    const Corners repeated{{triangle[0], triangle[0], triangle[2]}};
    check(disabled.add(repeated) == Indices{1, 2, 3}, "Expected separate repeated corners");
    check(disabled.add(repeated) == Indices{4, 5, 6}, "Expected consecutive face indices");
    check(disabled.points().size() == 6 && disabled.points()[4] == repeated[1],
          "Expected every corner to be stored");
}

} // namespace

int main() {
    try {
        check_repeated_triangle();
        check_distance();
        check_winding();
        check_exact_and_disabled();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
