#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>

namespace stl2obj {

inline bool parse_coordinate(std::string_view token, float& value) {
    if (token.find_first_not_of("0123456789+-.eE") != std::string_view::npos) {
        return false;
    }

    // Parse in a wider type so older libc++ versions accept float subnormals.
    std::istringstream input{std::string{token}};
    input.imbue(std::locale::classic());
    double decimal{};
    if (!(input >> std::noskipws >> decimal) || !input.eof() || !std::isfinite(decimal)) {
        return false;
    }

    // Our max_digits10 spelling of FLT_MAX lies just above it. Accept
    // decimals that round to the largest finite float without an out-of-range cast.
    constexpr float max_float = std::numeric_limits<float>::max();
    constexpr double limit = max_float;
    static const double midpoint = limit + (limit - std::nextafter(max_float, 0.0f)) / 2;
    if (std::abs(decimal) >= midpoint) {
        return false;
    }
    value = static_cast<float>(std::clamp(decimal, -limit, limit));
    return true;
}

} // namespace stl2obj
