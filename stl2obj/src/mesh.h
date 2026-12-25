#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace stl2obj {

using Point = std::array<float, 3>;

struct Triangle {
    Point normal{};
    std::array<Point, 3> vertices{};
    std::uint16_t attribute{};
};

using Mesh = std::vector<Triangle>;

struct MeshDocument {
    Mesh triangles;
    std::string name;
};

using Progress = std::function<void(std::size_t done, std::size_t total)>;

enum class MeshIssue { none, malformed, empty, degenerate };

class FormatError : public std::runtime_error {
public:
    explicit FormatError(const std::string& message, MeshIssue issue = MeshIssue::malformed)
        : std::runtime_error(message), issue(issue) {}

    MeshIssue issue;
};

} // namespace stl2obj
