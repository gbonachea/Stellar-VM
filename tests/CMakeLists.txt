find_package(Qt6 REQUIRED COMPONENTS Test Core)
add_executable(stellarvm_tests
  test_vmdefinition.cpp
)
target_link_libraries(stellarvm_tests PRIVATE stellarvm_core Qt6::Test Qt6::Core)
target_include_directories(stellarvm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_test(NAME stellarvm_tests COMMAND stellarvm_tests)
