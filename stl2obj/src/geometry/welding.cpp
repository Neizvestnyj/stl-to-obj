#include "welding.h"

#include <cmath>
#include <functional>

namespace stl2obj::geometry {
namespace {

constexpr double weld_distance_squared = 1e-8;
constexpr double cells_per_unit = 1e4;

Vector cell_for(const Point& point) {
    return {std::floor(point[0] * cells_per_unit), std::floor(point[1] * cells_per_unit),
            std::floor(point[2] * cells_per_unit)};
}

bool can_merge(const Point& candidate, const std::array<Point, 3>& triangle,
               const std::array<Point, 3>& positions, std::size_t current) {
    for (std::size_t i = 0; i < triangle.size(); ++i) {
        if (triangle[i] != triangle[current] &&
            (triangle[i] == candidate || (i < current && positions[i] == candidate))) {
            return false;
        }
    }
    return true;
}

} // namespace

std::size_t VertexTable::CellHash::operator()(const Vector& cell) const {
    std::size_t hash{};
    for (double coordinate : cell) {
        hash ^= std::hash<double>{}(coordinate) + 0x9e3779b9U + (hash << 6) + (hash >> 2);
    }
    return hash;
}

std::array<std::size_t, 3> VertexTable::add(const std::array<Point, 3>& triangle) {
    std::array<std::size_t, 3> indices{};
    auto positions = triangle;
    for (std::size_t i = 0; i < triangle.size(); ++i) {
        const auto& point = triangle[i];
        if (!std::isfinite(point[0]) || !std::isfinite(point[1]) || !std::isfinite(point[2])) {
            throw FormatError("OBJ vertex contains a nonfinite coordinate");
        }
        indices[i] = find_nearby(triangle, positions, i);
        if (indices[i]) {
            positions[i] = points_[indices[i] - 1];
        }
    }

    if (positions != triangle &&
        dot(triangle_normal(triangle[0], triangle[1], triangle[2]),
            triangle_normal(positions[0], positions[1], positions[2])) <= 0) {
        for (std::size_t i = 0; i < triangle.size(); ++i) {
            if (positions[i] != triangle[i]) {
                indices[i] = 0;
            }
        }
        positions = triangle;
    }

    for (std::size_t i = 0; i < positions.size(); ++i) {
        if (indices[i]) {
            continue;
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (positions[j] == positions[i]) {
                indices[i] = indices[j];
                break;
            }
        }
        if (!indices[i]) {
            auto& head = cells_[cell_for(positions[i])];
            next_.push_back(head);
            try {
                points_.push_back(positions[i]);
            } catch (...) {
                next_.pop_back();
                throw;
            }
            head = points_.size();
            indices[i] = head;
        }
    }
    return indices;
}

const std::vector<Point>& VertexTable::points() const {
    return points_;
}

std::size_t VertexTable::find_in_cell(const Vector& cell, const std::array<Point, 3>& triangle,
                                      const std::array<Point, 3>& positions,
                                      std::size_t current) const {
    const auto found = cells_.find(cell);
    if (found == cells_.end()) {
        return 0;
    }
    std::size_t nearby{};
    for (std::size_t id = found->second; id != 0; id = next_[id - 1]) {
        const auto& point = points_[id - 1];
        if (point == triangle[current]) {
            return id;
        }
        const auto delta = offset(triangle[current], point);
        if (!nearby && dot(delta, delta) <= weld_distance_squared &&
            can_merge(point, triangle, positions, current)) {
            nearby = id;
        }
    }
    return nearby;
}

std::size_t VertexTable::find_nearby(const std::array<Point, 3>& triangle,
                                     const std::array<Point, 3>& positions,
                                     std::size_t current) const {
    const auto cell = cell_for(triangle[current]);
    if (const auto index = find_in_cell(cell, triangle, positions, current)) {
        return index;
    }
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            for (int z = -1; z <= 1; ++z) {
                const Vector neighbour{cell[0] + x, cell[1] + y, cell[2] + z};
                if (neighbour != cell) {
                    if (const auto index = find_in_cell(neighbour, triangle, positions, current)) {
                        return index;
                    }
                }
            }
        }
    }
    return 0;
}

} // namespace stl2obj::geometry
