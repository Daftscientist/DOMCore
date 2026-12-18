cmake_minimum_required(VERSION 3.16)
project(domcore VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(domcore SHARED
    src/utf.cpp
    src/dom.cpp
    src/html.cpp
    src/xml.cpp
    src/selector.cpp
    src/abi.cpp
)
target_include_directories(domcore
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
           $<INSTALL_INTERFACE:include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_definitions(domcore PRIVATE DOMCORE_BUILDING)
target_compile_options(domcore PRIVATE -Wall -Wextra -Wno-unused-parameter)
set_target_properties(domcore PROPERTIES
    OUTPUT_NAME domcore
    VERSION ${PROJECT_VERSION}
    SOVERSION 0
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

include(GNUInstallDirs)
install(TARGETS domcore
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES include/domcore.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
