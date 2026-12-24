#pragma once

#include "predicates.h"

#include <array>
#include <cstddef>
#include <optional>
#include <unordered_map>
#include <vector>

namespace stl2obj::geometry {

void validate_weld_tolerance(std::optional<double> tolerance);

class VertexTable {
public:
    explicit VertexTable(std::optional<double> tolerance = 1e-4);

    // The returned indices are one-based.
    std::array<std::size_t, 3> add(const std::array<Point, 3>& triangle);
    const std::vector<Point>& points() const;

private:
    struct CoordinateHash {
        template <typename T> std::size_t operator()(const std::array<T, 3>& coordinates) const;
    };

    Vector cell_for(const Point& point) const;
    bool within_tolerance(const Vector& delta) const;
    std::size_t find_in_cell(const Vector& cell, const std::array<Point, 3>& triangle,
                             const std::array<Point, 3>& positions, std::size_t current) const;
    std::size_t find_nearby(const std::array<Point, 3>& triangle,
                            const std::array<Point, 3>& positions, std::size_t current) const;

    bool enabled_;
    double tolerance_;
    std::vector<Point> points_;
    std::unordered_map<Point, std::size_t, CoordinateHash> exact_;
    std::vector<std::size_t> next_;
    std::unordered_map<Vector, std::size_t, CoordinateHash> cells_;
};

} // namespace stl2obj::geometry
