#pragma once

#include "mesh.h"

#include <algorithm>
#include <cstdint>
#include <istream>
#include <limits>
#include <optional>
#include <string>

namespace stl2obj {

struct ConversionLimits {
    std::optional<std::uint64_t> max_input_bytes;
    std::optional<std::uint64_t> max_vertices;
    std::optional<std::uint64_t> max_triangles;
    std::optional<std::uint64_t> max_face_vertices;

    void check_input(std::uint64_t bytes, std::uint64_t added = 0) const {
        check("max_input_bytes", max_input_bytes, bytes, added);
    }

    void check_vertex(std::uint64_t previous) const {
        check("max_vertices", max_vertices, previous, 1);
    }

    void check_face_vertex(std::uint64_t previous) const {
        check("max_face_vertices", max_face_vertices, previous, 1);
    }

    void check_triangles(std::uint64_t previous, std::uint64_t added) const {
        check("max_triangles", max_triangles, previous, added);
    }

    void check_facets(std::uint64_t previous, std::uint64_t added) const {
        check_triangles(previous, added);
        constexpr auto max_facets = std::numeric_limits<std::uint64_t>::max() / 3;
        if (previous > max_facets || added > max_facets - previous) {
            throw FormatError("STL vertex count overflow");
        }
        check("max_vertices", max_vertices, (previous + added) * 3);
    }

private:
    static void check(const char* name, std::optional<std::uint64_t> maximum,
                      std::uint64_t previous, std::uint64_t added = 0) {
        if (!maximum || (previous <= *maximum && added <= *maximum - previous)) {
            return;
        }
        const auto room = std::numeric_limits<std::uint64_t>::max() - previous;
        const auto observed = previous + std::min(room, added);
        throw FormatError(std::string(name) + " exceeded: maximum " + std::to_string(*maximum) +
                              ", observed " + std::to_string(observed),
                          MeshIssue::limit, {name, *maximum, observed});
    }
};

// A file can grow after the initial size check. Bound extraction itself, including
// getline and formatted token reads, before they can allocate an unbounded string.
template <typename Parser>
auto read_text(std::istream& input, const ConversionLimits& limits, Parser parse) {
    if (!limits.max_input_bytes) {
        return parse(input);
    }

    class BoundedBuffer : public std::streambuf {
    public:
        BoundedBuffer(std::streambuf& source, const ConversionLimits& limits, std::uint64_t maximum)
            : source_(source), limits_(limits), maximum_(maximum), remaining_(maximum) {}

    private:
        int_type underflow() override {
            if (remaining_ == 0) {
                if (source_.sgetc() != traits_type::eof()) {
                    limits_.check_input(maximum_, 1);
                }
                return traits_type::eof();
            }
            const auto request = std::min<std::uint64_t>(remaining_, sizeof(buffer_));
            const auto count = source_.sgetn(buffer_, static_cast<std::streamsize>(request));
            if (count <= 0) {
                return traits_type::eof();
            }
            remaining_ -= static_cast<std::uint64_t>(count);
            setg(buffer_, buffer_, buffer_ + count);
            return traits_type::to_int_type(*gptr());
        }

        std::streambuf& source_;
        const ConversionLimits& limits_;
        std::uint64_t maximum_;
        std::uint64_t remaining_;
        char buffer_[8192];
    };

    auto& source = *input.rdbuf();
    const auto start = source.pubseekoff(0, std::ios::cur, std::ios::in);
    BoundedBuffer buffer(source, limits, *limits.max_input_bytes);
    std::istream bounded(&buffer);
    bounded.imbue(input.getloc());
    bounded.exceptions(std::ios::badbit);
    auto result = parse(bounded);

    // Buffered reads can report EOF even after a progress callback appends data.
    // Recheck seekable inputs relative to the original read position.
    if (start != std::streampos(-1)) {
        const auto end = source.pubseekoff(0, std::ios::end, std::ios::in);
        if (end > start) {
            limits.check_input(static_cast<std::uint64_t>(end - start));
        }
    }
    return result;
}

} // namespace stl2obj
