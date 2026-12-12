#pragma once

#include <filesystem>
#include <functional>
#include <iosfwd>

namespace stl2obj {

void write_output(const std::filesystem::path& destination,
                  const std::function<void(std::ostream&)>& write);

} // namespace stl2obj
