foreach(format IN ITEMS stl obj)
    set(target "stl2obj_fuzz_${format}")
    # Compile the codec itself with coverage and sanitizers for this executable.
    add_executable(${target} "${format}.cpp" "${STL2OBJ_SOURCE_DIR}/${format}.cpp")
    target_include_directories(${target} PRIVATE "${STL2OBJ_SOURCE_DIR}")
    target_compile_options(${target} PRIVATE
        -fsanitize=fuzzer-no-link,address,undefined
        -fno-sanitize-recover=undefined
        -fno-omit-frame-pointer
    )
    target_link_options(${target} PRIVATE -fsanitize=fuzzer,address,undefined)
endforeach()

target_sources(stl2obj_fuzz_obj PRIVATE
    "${STL2OBJ_SOURCE_DIR}/geometry/triangulation.cpp"
    "${STL2OBJ_SOURCE_DIR}/geometry/welding.cpp"
)
