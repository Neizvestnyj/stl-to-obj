add_executable(stl2obj_baseline baseline.cpp)
target_link_libraries(stl2obj_baseline PRIVATE stl2obj_core)

foreach(test IN ITEMS obj_to_stl stl_modes empty_mesh)
    set(test_dir "${CMAKE_CURRENT_BINARY_DIR}/${test}")
    file(MAKE_DIRECTORY "${test_dir}")
    add_test(
        NAME native.${test}
        COMMAND stl2obj_baseline "${test}" "${PROJECT_SOURCE_DIR}/tests/fixtures"
        WORKING_DIRECTORY "${test_dir}"
    )
endforeach()
