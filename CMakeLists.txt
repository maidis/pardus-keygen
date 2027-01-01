cmake_minimum_required(VERSION 3.21)

project(pardus-keygen
    VERSION 2.0.0
    DESCRIPTION "Multi-distro Linux Keygen (Qt 6 port of pardus-keygen)"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Svg Multimedia)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

set(PROJECT_SOURCES
    src/main.cpp
    src/mainwindow.hpp
    src/mainwindow.cpp
    src/distroregistry.hpp
    src/distroregistry.cpp
    src/xmaudioplayer.hpp
    src/xmaudioplayer.cpp
    src/jar_xm_impl.c
    resources.qrc
)

qt_add_executable(pardus-keygen
    ${PROJECT_SOURCES}
)

target_include_directories(pardus-keygen PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

target_link_libraries(pardus-keygen PRIVATE
    Qt6::Widgets
    Qt6::Svg
    Qt6::Multimedia
)

if(UNIX AND NOT APPLE)
    target_link_libraries(pardus-keygen PRIVATE m)
endif()

# Keep third-party C decoder warning-free while enforcing strict warnings on our C++ code
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    set_source_files_properties(src/jar_xm_impl.c PROPERTIES COMPILE_OPTIONS "-w")
    target_compile_options(pardus-keygen PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic>
    )
elseif(MSVC)
    set_source_files_properties(src/jar_xm_impl.c PROPERTIES COMPILE_OPTIONS "/W0")
    target_compile_options(pardus-keygen PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:/W4>
    )
endif()

set_target_properties(pardus-keygen PROPERTIES
    MACOSX_BUNDLE FALSE
    WIN32_EXECUTABLE TRUE
)
