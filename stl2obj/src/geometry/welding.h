#pragma once

#include "predicates.h"

#include <array>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace stl2obj::geometry {

class VertexTable {
public:
    // The returned indices are one-based.
    std::array<std::size_t, 3> add(const std::array<Point, 3>& triangle);
    const std::vector<Point>& points() const;

private:
    struct CellHash {
        std::size_t operator()(const Vector& cell) const;
    };

    std::size_t find_in_cell(const Vector& cell, const std::array<Point, 3>& triangle,
                             const std::array<Point, 3>& positions, std::size_t current) const;
    std::size_t find_nearby(const std::array<Point, 3>& triangle,
                            const std::array<Point, 3>& positions, std::size_t current) const;

    std::vector<Point> points_;
    std::vector<std::size_t> next_;
    std::unordered_map<Vector, std::size_t, CellHash> cells_;
};

} // namespace stl2obj::geometry
