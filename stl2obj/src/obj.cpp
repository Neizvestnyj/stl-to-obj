#include "obj.h"

#include "number.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <istream>
#include <limits>
#include <locale>
#include <ostream>
#include <string>
#include <unordered_map>

namespace stl2obj {
namespace {

[[noreturn]] void obj_error(std::size_t line, std::string_view message) {
    throw FormatError("OBJ line " + std::to_string(line) + ": " + std::string(message));
}

std::string_view take_token(std::string_view& text) {
    constexpr std::string_view whitespace = " \t\r\n\v\f";
    const auto start = text.find_first_not_of(whitespace);
    if (start == std::string_view::npos) {
        text = {};
        return {};
    }
    text.remove_prefix(start);
    const auto end = text.find_first_of(whitespace);
    const auto token = text.substr(0, end);
    text.remove_prefix(token.size());
    return token;
}

std::string_view without_plus(std::string_view token) {
    if (token.starts_with('+')) {
        token.remove_prefix(1);
        if (token.starts_with('-') || token.starts_with('+')) {
            return {};
        }
    }
    return token;
}

float read_coordinate(std::string_view token, std::size_t line) {
    float value{};
    if (parse_coordinate(token, value)) {
        return value;
    }
    obj_error(line, "invalid coordinate");
}

std::size_t read_index(std::string_view token, std::size_t count, std::size_t line) {
    token = without_plus(token);
    if (!token.empty()) {
        std::int64_t value{};
        const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
        if (result.ec == std::errc{} && result.ptr == token.data() + token.size() && value != 0) {
            if (value > 0) {
                const auto index = static_cast<std::uint64_t>(value - 1);
                if (index < count) {
                    return static_cast<std::size_t>(index);
                }
            } else {
                const auto index = static_cast<std::uint64_t>(-(value + 1));
                if (index < count) {
                    return count - static_cast<std::size_t>(index) - 1;
                }
            }
        }
    }
    obj_error(line, "invalid face index");
}

struct Records {
    std::vector<Point> vertices;
    std::size_t textures{};
    std::size_t normals{};
};

void read_coordinates(std::string_view record, std::string_view text, Records& records,
                      std::size_t line) {
    const std::size_t limit = record == "v" ? 7 : 3;
    Point point{};
    std::size_t count{};
    for (auto token = take_token(text); !token.empty(); token = take_token(text)) {
        if (count == limit) {
            obj_error(line, "too many coordinates");
        }
        const float value = read_coordinate(token, line);
        if (count < point.size()) {
            point[count] = value;
        }
        ++count;
    }

    if (record == "v") {
        // The optional vertex weight and common RGB(A) extensions leave XYZ intact.
        if (count < 3 || count == 5) {
            obj_error(line, "invalid number of vertex coordinates");
        }
        records.vertices.push_back(point);
    } else if (record == "vt") {
        if (count == 0) {
            obj_error(line, "missing texture coordinate");
        }
        ++records.textures;
    } else {
        if (count != 3) {
            obj_error(line, "expected three normal coordinates");
        }
        ++records.normals;
    }
}

std::size_t face_vertex(std::string_view token, const Records& records, std::size_t line) {
    const auto first_slash = token.find('/');
    const std::size_t vertex = read_index(token.substr(0, first_slash), records.vertices.size(), line);
    if (first_slash != std::string_view::npos) {
        token.remove_prefix(first_slash + 1);
        const auto second_slash = token.find('/');
        const auto texture = token.substr(0, second_slash);
        if (!texture.empty() || second_slash == std::string_view::npos) {
            read_index(texture, records.textures, line);
        }
        if (second_slash != std::string_view::npos) {
            read_index(token.substr(second_slash + 1), records.normals, line);
        }
    }
    return vertex;
}

using Vector = std::array<double, 3>;
using Projected = std::array<double, 2>;

Vector offset(const Point& point, const Point& origin) {
    return {static_cast<double>(point[0]) - origin[0], static_cast<double>(point[1]) - origin[1],
            static_cast<double>(point[2]) - origin[2]};
}

double dot(const Vector& left, const Vector& right) {
    return left[0] * right[0] + left[1] * right[1] + left[2] * right[2];
}

double oriented_area(const Projected& a, const Projected& b, const Projected& c) {
    const double left = (b[0] - a[0]) * (c[1] - a[1]);
    const double right = (b[1] - a[1]) * (c[0] - a[0]);
    const double determinant = left - right;
    const double error = 8 * std::numeric_limits<double>::epsilon() * (std::abs(left) + std::abs(right));
    if (std::abs(determinant) > error || (left == 0 && right == 0)) {
        return determinant;
    }

    // Each product of two original float coordinates is exact in double. Keep
    // the rounding remainder of each sum so a small area can survive cancellation.
    const std::array terms{a[0] * b[1], -a[1] * b[0], b[0] * c[1],
                           -b[1] * c[0], c[0] * a[1], -c[1] * a[0]};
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

Projected project(const Point& point, std::size_t axis) {
    return {point[(axis + 1) % 3], point[(axis + 2) % 3]};
}

Vector triangle_normal(const Point& a, const Point& b, const Point& c) {
    Vector normal{};
    for (std::size_t axis = 0; axis < normal.size(); ++axis) {
        normal[axis] = oriented_area(project(a, axis), project(b, axis), project(c, axis));
    }
    return normal;
}

Triangle make_triangle(const Point& a, const Point& b, const Point& c, std::size_t line) {
    const auto normal = triangle_normal(a, b, c);
    const double length = std::hypot(normal[0], normal[1], normal[2]);
    if (length == 0) {
        obj_error(line, "degenerate triangle");
    }
    return {{static_cast<float>(normal[0] / length), static_cast<float>(normal[1] / length),
             static_cast<float>(normal[2] / length)}, {a, b, c}};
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
    return (abc * abd < 0 && cda * cdb < 0) ||
           (abc == 0 && in_bounds(c, a, b)) || (abd == 0 && in_bounds(d, a, b)) ||
           (cda == 0 && in_bounds(a, c, d)) || (cdb == 0 && in_bounds(b, c, d));
}

void check_polygon(const std::vector<Projected>& points, std::size_t line) {
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % points.size()];
        const auto& c = points[(i + 2) % points.size()];
        if (a == b || (orientation(a, b, c) == 0 && (in_bounds(c, a, b) || in_bounds(a, b, c)))) {
            obj_error(line, "polygon has overlapping or collapsed edges");
        }
        // Adjacent edges already share an endpoint. Check each other pair once.
        const std::size_t end = i == 0 ? points.size() - 1 : points.size();
        for (std::size_t j = i + 2; j < end; ++j) {
            if (intersects(a, b, points[j], points[(j + 1) % points.size()])) {
                obj_error(line, "polygon is self-intersecting");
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
                                       const std::vector<std::size_t>& face,
                                       const Vector& normal, std::size_t axis, std::size_t line) {
    const double length = std::hypot(normal[0], normal[1], normal[2]);
    if (length == 0) {
        obj_error(line, "degenerate polygon");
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
        obj_error(line, "nonplanar polygon");
    }
    return result;
}

bool inside_ear(const Projected& point, const Projected& a, const Projected& b, const Projected& c,
                int winding) {
    return orientation(a, b, point) * winding >= 0 &&
           orientation(b, c, point) * winding >= 0 &&
           orientation(c, a, point) * winding >= 0;
}

void triangulate(std::vector<std::size_t>& face, const std::vector<Point>& vertices, Mesh& result,
                 std::size_t line) {
    if (face.size() < 3) {
        obj_error(line, "face requires at least three vertices");
    }
    if (face.size() == 3) {
        result.push_back(make_triangle(vertices[face[0]], vertices[face[1]], vertices[face[2]], line));
        return;
    }

    const auto normal = polygon_normal(vertices, face);
    const auto axis = static_cast<std::size_t>(
        std::max_element(normal.begin(), normal.end(), [](double a, double b) {
            return std::abs(a) < std::abs(b);
        }) - normal.begin());
    const auto points = project_polygon(vertices, face, normal, axis, line);
    check_polygon(points, line);
    // The lexicographically smallest corner is convex in a simple polygon.
    // Its orientation gives the winding even for a concave face with large cancelling areas.
    const auto first = static_cast<std::size_t>(std::min_element(points.begin(), points.end()) - points.begin());
    const auto previous = first == 0 ? points.size() - 1 : first - 1;
    const int winding = orientation(points[previous], points[first], points[(first + 1) % points.size()]);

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
            result.push_back(make_triangle(vertices[face[a]], vertices[face[b]], vertices[face[c]], line));
            corners[a].next = c;
            corners[c].previous = a;
            --remaining;
            checked = 0;
        } else if (++checked == remaining) {
            obj_error(line, "could not triangulate polygon");
        }
        b = c;
    }
    const auto [a, c] = corners[b];
    result.push_back(make_triangle(vertices[face[a]], vertices[face[b]], vertices[face[c]], line));
}

std::size_t remaining_bytes(std::streambuf& buffer) {
    const auto unknown = std::streampos(-1);
    const auto start = buffer.pubseekoff(0, std::ios::cur, std::ios::in);
    if (start == unknown) {
        return 0;
    }
    const auto end = buffer.pubseekoff(0, std::ios::end, std::ios::in);
    if (end == unknown) {
        return 0;
    }
    if (buffer.pubseekpos(start, std::ios::in) == unknown) {
        throw std::ios_base::failure("Could not restore OBJ input position");
    }
    if (end <= start || static_cast<std::uintmax_t>(end - start) > std::numeric_limits<std::size_t>::max()) {
        return 0;
    }
    return static_cast<std::size_t>(end - start);
}

constexpr double weld_distance_squared = 1e-8;
constexpr double cells_per_unit = 1e4;

struct CellHash {
    std::size_t operator()(const Vector& cell) const {
        std::size_t hash{};
        for (double coordinate : cell) {
            hash ^= std::hash<double>{}(coordinate) + 0x9e3779b9U + (hash << 6) + (hash >> 2);
        }
        return hash;
    }
};

class VertexTable {
public:
    std::array<std::size_t, 3> add(const std::array<Point, 3>& triangle) {
        std::array<std::size_t, 3> indices{};
        auto positions = triangle;
        for (std::size_t i = 0; i < triangle.size(); ++i) {
            const auto& point = triangle[i];
            if (!std::isfinite(point[0]) || !std::isfinite(point[1]) || !std::isfinite(point[2])) {
                throw FormatError("OBJ vertex contains a nonfinite coordinate");
            }
            indices[i] = find_nearby(triangle, positions, i);
            if (indices[i]) {
                positions[i] = vertices_[indices[i] - 1].point;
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
                vertices_.push_back({positions[i], head});
                head = vertices_.size();
                indices[i] = head;
            }
        }
        return indices;
    }

    void write(std::ostream& output) const {
        for (const auto& vertex : vertices_) {
            const auto& point = vertex.point;
            output << "v " << point[0] << ' ' << point[1] << ' ' << point[2] << '\n';
        }
    }

private:
    struct Vertex {
        Point point;
        std::size_t next;
    };

    static Vector cell_for(const Point& point) {
        return {std::floor(point[0] * cells_per_unit), std::floor(point[1] * cells_per_unit),
                std::floor(point[2] * cells_per_unit)};
    }

    static bool can_merge(const Point& candidate, const std::array<Point, 3>& triangle,
                          const std::array<Point, 3>& positions, std::size_t current) {
        for (std::size_t i = 0; i < triangle.size(); ++i) {
            if (triangle[i] != triangle[current] &&
                (triangle[i] == candidate || (i < current && positions[i] == candidate))) {
                return false;
            }
        }
        return true;
    }

    std::size_t find_in_cell(const Vector& cell, const std::array<Point, 3>& triangle,
                             const std::array<Point, 3>& positions, std::size_t current) const {
        const auto found = cells_.find(cell);
        if (found == cells_.end()) {
            return 0;
        }
        std::size_t nearby{};
        for (std::size_t id = found->second; id != 0; id = vertices_[id - 1].next) {
            const auto& point = vertices_[id - 1].point;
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

    std::size_t find_nearby(const std::array<Point, 3>& triangle,
                            const std::array<Point, 3>& positions, std::size_t current) const {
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

    std::vector<Vertex> vertices_;
    std::unordered_map<Vector, std::size_t, CellHash> cells_;
};

std::string safe_name(std::string_view name) {
    std::string result(name);
    for (auto& character : result) {
        const auto byte = static_cast<unsigned char>(character);
        if (byte < 32 || byte == 127 || character == '#' || character == '\\') {
            character = '_';
        }
    }
    return result.find_first_not_of(' ') == std::string::npos ? "stl2obj" : result;
}

} // namespace

Mesh read_obj(std::istream& input, const Progress& progress) {
    if (!input) {
        throw std::ios_base::failure("Could not read OBJ input");
    }
    const auto total = progress ? remaining_bytes(*input.rdbuf()) : 0;
    if (progress) {
        progress(0, total);
    }
    std::size_t bytes{};
    std::size_t line_number{};
    std::string line;
    Records records;
    std::vector<std::size_t> face;
    Mesh result;
    while (std::getline(input, line)) {
        ++line_number;
        std::string_view text(line);
        if (line_number == 1 && text.starts_with("\xEF\xBB\xBF")) {
            text.remove_prefix(3);
        }
        text = text.substr(0, text.find('#'));
        const auto record = take_token(text);
        if (record == "v" || record == "vt" || record == "vn") {
            read_coordinates(record, text, records, line_number);
        } else if (record == "f") {
            face.clear();
            for (auto token = take_token(text); !token.empty(); token = take_token(text)) {
                face.push_back(face_vertex(token, records, line_number));
            }
            triangulate(face, records.vertices, result, line_number);
        }
        if (progress) {
            bytes += line.size() + !input.eof();
            progress(total ? std::min(bytes, total) : line_number, total);
        }
    }
    if (!input.eof() || input.bad()) {
        throw std::ios_base::failure("Could not read OBJ input");
    }
    if (progress) {
        const auto processed = total ? total : line_number;
        progress(processed, processed);
    }
    return result;
}

void write_obj(std::ostream& output, const Mesh& mesh, std::string_view name) {
    if (!output) {
        throw std::ios_base::failure("Could not write OBJ output");
    }
    VertexTable vertices;
    std::vector<std::array<std::size_t, 3>> faces;
    faces.reserve(mesh.size());
    for (const auto& triangle : mesh) {
        faces.push_back(vertices.add(triangle.vertices));
    }
    std::ostream destination(nullptr);
    destination.imbue(std::locale::classic());
    destination.rdbuf(output.rdbuf());
    destination.precision(std::numeric_limits<float>::max_digits10);
    destination << "o " << safe_name(name) << '\n';
    vertices.write(destination);
    for (const auto& face : faces) {
        destination << "f " << face[0] << ' ' << face[1] << ' ' << face[2] << '\n';
    }
    if (!destination) {
        throw std::ios_base::failure("Could not write OBJ output");
    }
}

} // namespace stl2obj
