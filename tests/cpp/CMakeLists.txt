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

add_executable(stl2obj_test_stl test_stl.cpp)
target_link_libraries(stl2obj_test_stl PRIVATE stl2obj_core)
add_test(NAME native.stl_codec COMMAND stl2obj_test_stl)

add_executable(stl2obj_test_obj test_obj.cpp)
target_link_libraries(stl2obj_test_obj PRIVATE stl2obj_core)
add_test(NAME native.obj_codec COMMAND stl2obj_test_obj)

add_executable(stl2obj_test_inspection test_inspection.cpp)
target_link_libraries(stl2obj_test_inspection PRIVATE stl2obj_core)
add_test(
    NAME native.inspection
    COMMAND stl2obj_test_inspection "${PROJECT_SOURCE_DIR}/tests/fixtures"
)

foreach(test IN ITEMS triangulation welding)
    add_executable(stl2obj_test_${test} test_${test}.cpp)
    target_link_libraries(stl2obj_test_${test} PRIVATE stl2obj_core)
    add_test(NAME native.${test} COMMAND stl2obj_test_${test})
endforeach()

add_executable(stl2obj_test_output test_output.cpp)
target_link_libraries(stl2obj_test_output PRIVATE stl2obj_core)
add_test(NAME native.atomic_output COMMAND stl2obj_test_output)

add_executable(stl2obj_test_conversion test_conversion.cpp)
target_link_libraries(stl2obj_test_conversion PRIVATE stl2obj_core)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/conversion")
add_test(
    NAME native.conversion
    COMMAND stl2obj_test_conversion "${PROJECT_SOURCE_DIR}/tests/fixtures"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/conversion"
)

add_test(NAME native.cli_usage_failure COMMAND stl2obj)
add_test(NAME native.cli_input_failure COMMAND stl2obj absent.obj never-written.stl)
set_tests_properties(native.cli_usage_failure native.cli_input_failure PROPERTIES WILL_FAIL TRUE)
