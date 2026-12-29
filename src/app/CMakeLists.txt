qt_add_executable(civ_app WIN32
    eventmodel.cpp
    eventmodel.h
    eventtext.cpp
    eventtext.h
    main.cpp
    mainwindow.cpp
    mainwindow.h
    monitorview.cpp
    monitorview.h)

set_target_properties(civ_app PROPERTIES OUTPUT_NAME civ-tester4icom)
target_link_libraries(civ_app PRIVATE civ_core civ_warnings Qt6::Widgets)
