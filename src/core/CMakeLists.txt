# Core library: no user interface, must never link Qt Gui or Widgets.
configure_file(version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/core/version.h" @ONLY)

add_library(civ_core STATIC
    about.cpp
    about.h
    busevent.cpp
    busevent.h
    buslink.cpp
    buslink.h
    clock.h
    counters.cpp
    counters.h
    frameparser.cpp
    frameparser.h
    portlist.cpp
    portlist.h
    serialtransport.cpp
    serialtransport.h
    selftest.cpp
    selftest.h
    transmitgate.cpp
    transmitgate.h
    transport.h
    uncertainty.cpp
    uncertainty.h)

target_include_directories(civ_core PUBLIC
    "${PROJECT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(civ_core PUBLIC Qt6::Core Qt6::SerialPort PRIVATE civ_warnings)
