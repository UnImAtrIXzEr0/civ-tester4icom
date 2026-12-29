qt_add_executable(tst_about tst_about.cpp)
target_link_libraries(tst_about PRIVATE civ_core civ_warnings Qt6::Test)
target_compile_definitions(tst_about PRIVATE
    EXPECTED_VERSION="${PROJECT_VERSION}"
    SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME tst_about COMMAND tst_about)

add_test(NAME cli_version COMMAND civ_cli --version)
set_tests_properties(cli_version PROPERTIES
    PASS_REGULAR_EXPRESSION "civ-tester4icom ${PROJECT_VERSION}")
