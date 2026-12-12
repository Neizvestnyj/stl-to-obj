#include "output.h"

#include <atomic>
#include <chrono>
#include <fstream>
#include <string>
#include <system_error>

#ifndef _WIN32
#include <cerrno>
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;

namespace stl2obj {
namespace {

bool reserve_directory(const fs::path& path, std::error_code& error) {
#ifdef _WIN32
    return fs::create_directory(path, error);
#else
    if (::mkdir(path.c_str(), S_IRWXU) == 0) {
        return true;
    }
    error = std::error_code(errno, std::generic_category());
    return false;
#endif
}

class StagedFile {
public:
    explicit StagedFile(const fs::path& parent) {
        static std::atomic<unsigned long long> sequence{};
        const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::string prefix = ".stl2obj-" + std::to_string(time) + "-";

        for (int attempt = 0; attempt < 128; ++attempt) {
            directory_ = parent / (prefix + std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)));
            path_ = directory_ / "output";
            std::error_code error;
            if (reserve_directory(directory_, error)) {
                return;
            }
            if (error && error != std::errc::file_exists) {
                throw fs::filesystem_error("Cannot create staging directory", directory_, error);
            }
        }
        throw fs::filesystem_error("Cannot reserve staging directory", parent,
                                   std::make_error_code(std::errc::file_exists));
    }

    StagedFile(const StagedFile&) = delete;
    StagedFile& operator=(const StagedFile&) = delete;

    ~StagedFile() {
        std::error_code ignored;
        fs::remove(path_, ignored);
        fs::remove(directory_, ignored);
    }

    const fs::path& path() const { return path_; }

private:
    fs::path directory_;
    fs::path path_;
};

} // namespace

void write_output(const fs::path& destination,
                  const std::function<void(std::ostream&)>& write) {
    const fs::path absolute = fs::absolute(destination);
    const auto previous = fs::symlink_status(absolute);
    if (fs::exists(previous) && !fs::is_regular_file(previous)) {
        throw fs::filesystem_error("Destination must be a regular file", absolute,
                                   std::make_error_code(std::errc::invalid_argument));
    }

    const StagedFile staged(absolute.parent_path());
    std::ofstream output;
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.open(staged.path(), std::ios::binary);
    write(output);
    output.close();
#ifndef _WIN32
    if (fs::is_regular_file(previous)) {
        constexpr auto modes = fs::perms::owner_all | fs::perms::group_all | fs::perms::others_all;
        fs::permissions(staged.path(), previous.permissions() & modes);
    }
#endif
    fs::rename(staged.path(), absolute);
}

} // namespace stl2obj
