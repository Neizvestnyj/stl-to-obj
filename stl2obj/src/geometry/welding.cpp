#include "welding.h"

#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>

namespace stl2obj::geometry {
namespace {

constexpr double default_tolerance = 1e-4;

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

void validate_weld_tolerance(std::optional<double> tolerance) {
    if (tolerance && (!std::isfinite(*tolerance) || *tolerance < 0)) {
        throw std::invalid_argument("weld_tolerance must be finite and nonnegative or None");
    }
}

VertexTable::VertexTable(std::optional<double> tolerance)
    : enabled_(tolerance.has_value()), tolerance_(tolerance.value_or(0)) {
    validate_weld_tolerance(tolerance);
}

template <typename T>
std::size_t VertexTable::CoordinateHash::operator()(const std::array<T, 3>& coordinates) const {
    std::size_t hash{};
    for (T coordinate : coordinates) {
        hash ^= std::hash<T>{}(coordinate) + 0x9e3779b9U + (hash << 6) + (hash >> 2);
    }
    return hash;
}

Vector VertexTable::cell_for(const Point& point) const {
    // Keep the original scaling and distance arithmetic for the default grid.
    if (tolerance_ == default_tolerance) {
        return {std::floor(point[0] * 1e4), std::floor(point[1] * 1e4), std::floor(point[2] * 1e4)};
    }
    return {std::floor(point[0] / tolerance_), std::floor(point[1] / tolerance_),
            std::floor(point[2] / tolerance_)};
}

bool VertexTable::within_tolerance(const Vector& delta) const {
    if (tolerance_ == default_tolerance) {
        return dot(delta, delta) <= 1e-8;
    }
    return std::hypot(delta[0], delta[1], delta[2]) <= tolerance_;
}

std::array<std::size_t, 3> VertexTable::add(const std::array<Point, 3>& triangle) {
    for (const auto& point : triangle) {
        if (!std::isfinite(point[0]) || !std::isfinite(point[1]) || !std::isfinite(point[2])) {
            throw FormatError("OBJ vertex contains a nonfinite coordinate");
        }
    }
    if (!enabled_) {
        const auto first = points_.size() + 1;
        points_.insert(points_.end(), triangle.begin(), triangle.end());
        return {first, first + 1, first + 2};
    }

    std::array<std::size_t, 3> indices{};
    // Distinct float coordinates cannot be closer than this. Avoid scaling by
    // zero or by a tolerance too small to form a finite grid.
    if (tolerance_ < std::numeric_limits<float>::denorm_min()) {
        for (std::size_t i = 0; i < triangle.size(); ++i) {
            auto& index = exact_[triangle[i]];
            if (!index) {
                points_.push_back(triangle[i]);
                index = points_.size();
            }
            indices[i] = index;
        }
        return indices;
    }

    auto positions = triangle;
    for (std::size_t i = 0; i < triangle.size(); ++i) {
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
        if (!nearby && within_tolerance(delta) && can_merge(point, triangle, positions, current)) {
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
