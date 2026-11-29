cmake_minimum_required(VERSION 3.15)
project(flavor VERSION 0.1.0 LANGUAGES C)

# Build options
option(BUILD_SHARED_LIBS "Build shared libraries instead of static" OFF)
option(BUILD_EXAMPLES "Build example applications" ON)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Directories
set(FLV_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(FLV_SOURCES
    source/core/error.c
    source/core/utf8.c
    source/widget/border.c
    source/core/canvas.c
    source/backend/flv_backend_linux.c
    source/widget/widget.c
    source/widget/text.c
    source/widget/window.c
    source/widget/list.c
    source/widget/layout.c
    source/widget/scrollbar.c
    source/widget/textbox.c
    source/widget/button.c
    source/widget/form.c
)

# Create the library (static or shared according to BUILD_SHARED_LIBS)
add_library(flavor ${FLV_SOURCES})

# --- INCLUSIONS ---
# BUILD_INTERFACE: Use 'include/' to compile the examples locally.
# INSTALL_INTERFACE: When installed, the headers will be in 'include/flavor/'.
# This allows users to do: #include <flavor/window.h>
target_include_directories(flavor PUBLIC
    $<BUILD_INTERFACE:${FLV_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:include>
)

if(WIN32)
    target_compile_definitions(flavor PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_definitions(flavor PRIVATE _XOPEN_SOURCE=700)
endif()

# --- EXAMPLES ---
if(BUILD_EXAMPLES)
    file(GLOB EXAMPLE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/examples/*.c)
    foreach(example_src ${EXAMPLE_SOURCES})
        get_filename_component(example_name ${example_src} NAME_WE)
        set(target_name "flavor_example_${example_name}")
        add_executable(${target_name} ${example_src})
        target_link_libraries(${target_name} PRIVATE flavor)
    endforeach()
endif()

# --- INSTALLATION (make install) ---
# Install the library (create libflavor.a or .so / .lib or .dll)
install(TARGETS flavor
    EXPORT flavorTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin  # For the .dll in Windows
)

# Install the headers in the flavor/ folder
# Copy all the .h files from include/ to include/flavor/
install(DIRECTORY ${FLV_INCLUDE_DIR}/
    DESTINATION include/flavor
    FILES_MATCHING PATTERN "*.h"
)

# Export the CMake configuration so other projects can:
# find_package(flavor REQUIRED)
install(EXPORT flavorTargets
    FILE flavorTargets.cmake
    NAMESPACE flavor::
    DESTINATION lib/cmake/flavor
)

# --- WARNINGS ---
if(MSVC)
    target_compile_options(flavor PRIVATE /W4)
else()
    target_compile_options(flavor PRIVATE -Wall -Wextra)
endif()
