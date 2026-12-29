# Core library: no user interface, must never link Qt Gui or Widgets.
configure_file(version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/core/version.h" @ONLY)

add_library(civ_core STATIC
    about.cpp
    about.h
    clock.h
    portlist.cpp
    portlist.h
    serialtransport.cpp
    serialtransport.h
    transmitgate.cpp
    transmitgate.h
    transport.h)

target_include_directories(civ_core PUBLIC
    "${PROJECT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(civ_core PUBLIC Qt6::Core Qt6::SerialPort PRIVATE civ_warnings)
