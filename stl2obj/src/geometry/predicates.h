#pragma once

#include "../mesh.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace stl2obj::geometry {

using Vector = std::array<double, 3>;
using Projected = std::array<double, 2>;

inline Vector offset(const Point& point, const Point& origin) {
    return {static_cast<double>(point[0]) - origin[0], static_cast<double>(point[1]) - origin[1],
            static_cast<double>(point[2]) - origin[2]};
}

inline double dot(const Vector& left, const Vector& right) {
    return left[0] * right[0] + left[1] * right[1] + left[2] * right[2];
}

inline double oriented_area(const Projected& a, const Projected& b, const Projected& c) {
    const double left = (b[0] - a[0]) * (c[1] - a[1]);
    const double right = (b[1] - a[1]) * (c[0] - a[0]);
    const double determinant = left - right;
    const double error =
        8 * std::numeric_limits<double>::epsilon() * (std::abs(left) + std::abs(right));
    if (std::abs(determinant) > error || (left == 0 && right == 0)) {
        return determinant;
    }

    // Each product of two original float coordinates is exact in double. Keep
    // the rounding remainder of each sum so a small area can survive cancellation.
    const std::array terms{a[0] * b[1],  -a[1] * b[0], b[0] * c[1],
                           -b[1] * c[0], c[0] * a[1],  -c[1] * a[0]};
    std::array<double, terms.size()> partials{};
    std::size_t count{};
    for (double term : terms) {
        std::size_t kept{};
        for (std::size_t i = 0; i < count; ++i) {
            const double sum = term + partials[i];
            const double rounded = sum - term;
            const double remainder = (term - (sum - rounded)) + (partials[i] - rounded);
            if (remainder != 0) {
                partials[kept++] = remainder;
            }
            term = sum;
        }
        partials[kept] = term;
        count = kept + 1;
    }
    double area{};
    for (std::size_t i = 0; i < count; ++i) {
        area += partials[i];
    }
    return area;
}

inline Projected project(const Point& point, std::size_t axis) {
    return {point[(axis + 1) % 3], point[(axis + 2) % 3]};
}

inline Vector triangle_normal(const Point& a, const Point& b, const Point& c) {
    Vector normal{};
    for (std::size_t axis = 0; axis < normal.size(); ++axis) {
        normal[axis] = oriented_area(project(a, axis), project(b, axis), project(c, axis));
    }
    return normal;
}

} // namespace stl2obj::geometry
