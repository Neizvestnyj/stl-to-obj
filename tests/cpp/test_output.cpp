#include "output.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;

namespace {

class TestDirectory {
public:
    TestDirectory() {
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        path = fs::temp_directory_path() / ("stl2obj-output-test-" + std::to_string(now));
        if (!fs::create_directory(path)) {
            throw std::runtime_error("test directory already exists");
        }
    }

    ~TestDirectory() {
        std::error_code ignored;
        fs::remove(path / "mesh.obj", ignored);
        fs::remove(path / "directory", ignored);
        fs::remove(path / "pipe", ignored);
        fs::remove(path, ignored);
    }

    fs::path path;
};

std::string read(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void check(bool valid, const char* message) {
    if (!valid) {
        throw std::runtime_error(message);
    }
}

void validate_output() {
    const TestDirectory directory;
    const fs::path destination = directory.path / "mesh.obj";
    stl2obj::write_output(destination, [](std::ostream& output) { output << "original"; });
    bool interrupted = false;
    try {
        stl2obj::write_output(destination, [](std::ostream& output) {
            output << "partial";
            throw std::runtime_error("stop");
        });
    } catch (const std::runtime_error& error) {
        interrupted = std::string(error.what()) == "stop";
    }
    check(interrupted, "interrupted writer must report its error");
    check(read(destination) == "original", "interrupted writer replaced the destination");

#ifndef _WIN32
    const auto private_mode = fs::perms::owner_read | fs::perms::owner_write;
    fs::permissions(destination, private_mode);
#endif
    stl2obj::write_output(destination, [](std::ostream& output) { output << "replacement"; });
    check(read(destination) == "replacement", "complete output did not replace the destination");
#ifndef _WIN32
    check(fs::status(destination).permissions() == private_mode, "replacement widened file permissions");
#endif

    const fs::path existing_directory = directory.path / "directory";
    fs::create_directory(existing_directory);
    bool rejected = false;
    try {
        stl2obj::write_output(existing_directory, [](std::ostream& output) { output << "file"; });
    } catch (const fs::filesystem_error&) {
        rejected = true;
    }
    check(rejected && fs::is_directory(existing_directory), "target directory was replaced");
    check(std::distance(fs::directory_iterator(directory.path), fs::directory_iterator{}) == 2,
          "staging files leaked");

#ifndef _WIN32
    const fs::path pipe = directory.path / "pipe";
    check(::mkfifo(pipe.c_str(), 0600) == 0, "cannot create test FIFO");
    bool pipe_rejected = false;
    try {
        stl2obj::write_output(pipe, [](std::ostream& output) { output << "file"; });
    } catch (const fs::filesystem_error&) {
        pipe_rejected = true;
    }
    check(pipe_rejected && fs::is_fifo(pipe), "destination FIFO was replaced");
#endif
}

} // namespace

int main() {
    try {
        validate_output();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
