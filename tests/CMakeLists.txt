function(civ_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE civ_core civ_warnings Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

civ_add_test(tst_about)
target_compile_definitions(tst_about PRIVATE
    EXPECTED_VERSION="${PROJECT_VERSION}"
    SOURCE_DIR="${PROJECT_SOURCE_DIR}")

civ_add_test(tst_transmitgate)
civ_add_test(tst_frameparser)
civ_add_test(tst_buslink)
civ_add_test(tst_selftest)
civ_add_test(tst_recording)
if(UNIX) # these use pseudo terminals
    civ_add_test(tst_serialtransport)
    civ_add_test(tst_bussession)
endif()

add_test(NAME cli_version COMMAND civ_cli --version)
set_tests_properties(cli_version PROPERTIES
    PASS_REGULAR_EXPRESSION "civ-tester4icom ${PROJECT_VERSION}")
