#include "triangulation.h"

#include "predicates.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace stl2obj::geometry {
namespace {

Triangle make_triangle(const Point& a, const Point& b, const Point& c) {
    const auto normal = triangle_normal(a, b, c);
    const double length = std::hypot(normal[0], normal[1], normal[2]);
    if (length == 0) {
        throw FormatError("degenerate triangle", MeshIssue::degenerate);
    }
    return {{static_cast<float>(normal[0] / length), static_cast<float>(normal[1] / length),
             static_cast<float>(normal[2] / length)},
            {a, b, c}};
}

int orientation(const Projected& a, const Projected& b, const Projected& c) {
    const double determinant = oriented_area(a, b, c);
    return (determinant > 0) - (determinant < 0);
}

bool in_bounds(const Projected& point, const Projected& a, const Projected& b) {
    return point[0] >= std::min(a[0], b[0]) && point[0] <= std::max(a[0], b[0]) &&
           point[1] >= std::min(a[1], b[1]) && point[1] <= std::max(a[1], b[1]);
}

bool intersects(const Projected& a, const Projected& b, const Projected& c, const Projected& d) {
    const int abc = orientation(a, b, c);
    const int abd = orientation(a, b, d);
    const int cda = orientation(c, d, a);
    const int cdb = orientation(c, d, b);
    return (abc * abd < 0 && cda * cdb < 0) || (abc == 0 && in_bounds(c, a, b)) ||
           (abd == 0 && in_bounds(d, a, b)) || (cda == 0 && in_bounds(a, c, d)) ||
           (cdb == 0 && in_bounds(b, c, d));
}

void check_polygon(const std::vector<Projected>& points) {
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % points.size()];
        const auto& c = points[(i + 2) % points.size()];
        if (a == b || (orientation(a, b, c) == 0 && (in_bounds(c, a, b) || in_bounds(a, b, c)))) {
            throw FormatError("polygon has overlapping or collapsed edges", MeshIssue::degenerate);
        }
        // Adjacent edges already share an endpoint. Check each other pair once.
        const std::size_t end = i == 0 ? points.size() - 1 : points.size();
        for (std::size_t j = i + 2; j < end; ++j) {
            if (intersects(a, b, points[j], points[(j + 1) % points.size()])) {
                throw FormatError("polygon is self-intersecting");
            }
        }
    }
}

Vector polygon_normal(const std::vector<Point>& vertices, const std::vector<std::size_t>& face) {
    Vector normal{};
    double strength{};
    const auto& origin = vertices[face.front()];
    for (std::size_t i = 2; i < face.size(); ++i) {
        const auto candidate = triangle_normal(origin, vertices[face[i - 1]], vertices[face[i]]);
        const double magnitude = dot(candidate, candidate);
        if (magnitude > strength) {
            normal = candidate;
            strength = magnitude;
        }
    }
    return normal;
}

std::vector<Projected> project_polygon(const std::vector<Point>& vertices,
                                       const std::vector<std::size_t>& face, const Vector& normal,
                                       std::size_t axis) {
    const double length = std::hypot(normal[0], normal[1], normal[2]);
    if (length == 0) {
        throw FormatError("degenerate polygon", MeshIssue::degenerate);
    }
    const auto& origin = vertices[face.front()];
    double scale{};
    double residual{};
    std::vector<Projected> result;
    result.reserve(face.size());
    for (std::size_t index : face) {
        const auto& vertex = vertices[index];
        const auto delta = offset(vertex, origin);
        scale = std::max({scale, std::abs(delta[0]), std::abs(delta[1]), std::abs(delta[2])});
        residual = std::max(residual, std::abs(dot(delta, normal) / length));
        result.push_back(project(vertex, axis));
    }
    if (residual > 8 * std::numeric_limits<float>::epsilon() * scale) {
        throw FormatError("nonplanar polygon");
    }
    return result;
}

bool inside_ear(const Projected& point, const Projected& a, const Projected& b, const Projected& c,
                int winding) {
    return orientation(a, b, point) * winding >= 0 && orientation(b, c, point) * winding >= 0 &&
           orientation(c, a, point) * winding >= 0;
}

} // namespace

void triangulate(const std::vector<std::size_t>& face, const std::vector<Point>& vertices,
                 const TriangleSink& triangle_sink) {
    if (face.size() < 3) {
        throw FormatError("face requires at least three vertices");
    }
    if (face.size() == 3) {
        triangle_sink(make_triangle(vertices[face[0]], vertices[face[1]], vertices[face[2]]));
        return;
    }

    const auto normal = polygon_normal(vertices, face);
    const auto axis = static_cast<std::size_t>(
        std::max_element(normal.begin(), normal.end(),
                         [](double a, double b) { return std::abs(a) < std::abs(b); }) -
        normal.begin());
    const auto points = project_polygon(vertices, face, normal, axis);
    check_polygon(points);
    // The lexicographically smallest corner is convex in a simple polygon.
    // Its orientation gives the winding even for a concave face with large cancelling areas.
    const auto first =
        static_cast<std::size_t>(std::min_element(points.begin(), points.end()) - points.begin());
    const auto previous = first == 0 ? points.size() - 1 : first - 1;
    const int winding =
        orientation(points[previous], points[first], points[(first + 1) % points.size()]);

    struct Corner {
        std::size_t previous;
        std::size_t next;
    };
    std::vector<Corner> corners;
    corners.reserve(face.size());
    for (std::size_t i = 0; i < face.size(); ++i) {
        corners.push_back({i == 0 ? face.size() - 1 : i - 1, (i + 1) % face.size()});
    }

    std::size_t remaining = face.size();
    std::size_t checked{};
    std::size_t b{};
    while (remaining > 3) {
        const auto [a, c] = corners[b];
        bool ear = orientation(points[a], points[b], points[c]) == winding;
        for (auto other = corners[c].next; ear && other != a; other = corners[other].next) {
            ear = !inside_ear(points[other], points[a], points[b], points[c], winding);
        }
        if (ear) {
            triangle_sink(make_triangle(vertices[face[a]], vertices[face[b]], vertices[face[c]]));
            corners[a].next = c;
            corners[c].previous = a;
            --remaining;
            checked = 0;
        } else if (++checked == remaining) {
            throw FormatError("could not triangulate polygon");
        }
        b = c;
    }
    const auto [a, c] = corners[b];
    triangle_sink(make_triangle(vertices[face[a]], vertices[face[b]], vertices[face[c]]));
}

void triangulate(const std::vector<std::size_t>& face, const std::vector<Point>& vertices,
                 Mesh& result) {
    triangulate(face, vertices, [&](const Triangle& triangle) { result.push_back(triangle); });
}

} // namespace stl2obj::geometry
