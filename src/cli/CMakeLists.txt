qt_add_executable(civ_cli
    main.cpp)

set_target_properties(civ_cli PROPERTIES OUTPUT_NAME civ-tester4icom-cli)
target_link_libraries(civ_cli PRIVATE civ_core civ_warnings)
