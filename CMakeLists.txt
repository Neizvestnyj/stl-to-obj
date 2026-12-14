cmake_minimum_required(VERSION 3.20)

project(stl2obj LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(STL2OBJ_BUILD_FUZZERS "Build the Clang libFuzzer parser harnesses" OFF)
if(STL2OBJ_BUILD_FUZZERS AND (NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR MSVC))
    message(FATAL_ERROR "STL2OBJ_BUILD_FUZZERS requires clang++ with the libFuzzer runtime")
endif()

include(CheckCXXSourceCompiles)
check_cxx_source_compiles([=[
    #include <bit>
    #include <cstddef>
    #include <filesystem>
    #include <span>
    #include <type_traits>

    int main() {
        std::byte bytes[] = {std::byte{1}};
        std::span<const std::byte> view{bytes};
        auto value = std::bit_cast<unsigned char>(view.front());
        [[maybe_unused]] constexpr auto order = std::endian::native;
        constexpr char8_t filename[] = {0xc3, 0xa9, u8'.', u8's', u8't', u8'l', 0};
        auto path = std::filesystem::path{filename}.u8string();
        static_assert(std::is_same_v<decltype(path), std::u8string>);
        return value == 1 && !path.empty() ? 0 : 1;
    }
]=] STL2OBJ_HAS_CXX20_LIBRARY)
if(NOT STL2OBJ_HAS_CXX20_LIBRARY)
    message(FATAL_ERROR "stl2obj requires C++20 std::span, std::bit_cast, std::endian, and char8_t filesystem paths")
endif()

set(STL2OBJ_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/stl2obj/src")
set(STL2OBJ_SOURCE_LIST "${STL2OBJ_SOURCE_DIR}/sources.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${STL2OBJ_SOURCE_LIST}")
file(STRINGS "${STL2OBJ_SOURCE_LIST}" STL2OBJ_CORE_SOURCES REGEX ".+")
list(TRANSFORM STL2OBJ_CORE_SOURCES PREPEND "${STL2OBJ_SOURCE_DIR}/")

add_library(stl2obj_core STATIC ${STL2OBJ_CORE_SOURCES})
target_include_directories(stl2obj_core PUBLIC "${STL2OBJ_SOURCE_DIR}")
target_compile_features(stl2obj_core PUBLIC cxx_std_20)

add_executable(stl2obj "${STL2OBJ_SOURCE_DIR}/main.cpp")
target_link_libraries(stl2obj PRIVATE stl2obj_core)
if(MINGW)
    target_link_options(stl2obj PRIVATE -municode)
endif()

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests/cpp)
endif()

if(STL2OBJ_BUILD_FUZZERS)
    add_subdirectory(tests/fuzz)
endif()
