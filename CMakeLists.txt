cmake_minimum_required(VERSION 3.15)
project(flavorcurses VERSION 0.1.0 LANGUAGES C)

# Opciones de compilación
option(BUILD_SHARED_LIBS "Build shared libraries instead of static" OFF)
option(BUILD_EXAMPLES "Build example applications" ON)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Directorios
set(FLV_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(FLV_SOURCES
    source/core/error.c
    source/widget/border.c
    source/backend/backend_ncurses.c
    source/widget/window.c
    source/widget/list.c
    source/widget/layout.c
    source/widget/scrollbar.c
    source/widget/inputarea.c
    source/widget/button.c
    source/widget/form.c
)

# Prefer ncursesw (wide character support) over plain ncurses.
# The wide variant is required for waddnwstr and other wide-char APIs
# that the TUI backend uses to render box-drawing characters and
# Nerd Font icons.
set(CURSES_NEED_WIDE TRUE)
set(CURSES_NEED_NCURSES TRUE)

# Crear la librería (estática o compartida según BUILD_SHARED_LIBS)
add_library(flavorcurses ${FLV_SOURCES})

# --- INCLUSIONES ---
# BUILD_INTERFACE: Usa 'include/' para compilar los ejemplos localmente.
# INSTALL_INTERFACE: Cuando se instale, los headers estarán en 'include/flavor/'.
# Esto permite que los usuarios hagan: #include <flavor/window.h>
target_include_directories(flavorcurses PUBLIC
    $<BUILD_INTERFACE:${FLV_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:include>
)

# --- DEPENDENCIAS ---
find_package(Curses REQUIRED)
target_include_directories(flavorcurses PUBLIC ${CURSES_INCLUDE_DIR})

if(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(flavorcurses PUBLIC ${CURSES_LIBRARIES} Threads::Threads)
else()
    target_link_libraries(flavorcurses PUBLIC ${CURSES_LIBRARIES})
    target_compile_definitions(flavorcurses PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

target_compile_definitions(flavorcurses PRIVATE _XOPEN_SOURCE=700)

# --- EJEMPLOS ---
if(BUILD_EXAMPLES)
    add_executable(tui_demo examples/tui_demo.c)
    target_link_libraries(tui_demo PRIVATE flavorcurses)

    # Para cuando actives el formulario:
    add_executable(form_demo examples/form_demo.c)
    target_link_libraries(form_demo PRIVATE flavorcurses)
endif()

# --- INSTALACIÓN (make install) ---
# 1. Instalar la librería (crea libflavorcurses.a o .so / .lib o .dll)
install(TARGETS flavorcurses
    EXPORT flavorcursesTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin # Para el .dll en Windows
)

# 2. Instalar los headers en la carpeta flavor/
# Copia todos los .h desde include/ hacia include/flavor/
install(DIRECTORY ${FLV_INCLUDE_DIR}/
    DESTINATION include/flavor
    FILES_MATCHING PATTERN "*.h"
)

# 3. Exportar la configuración de CMake para que otros proyectos
#    puedan hacer: find_package(flavorcurses REQUIRED)
install(EXPORT flavorcursesTargets
    FILE flavorcursesTargets.cmake
    NAMESPACE flavorcurses::
    DESTINATION lib/cmake/flavorcurses
)

# --- WARNINGS ---
if(MSVC)
    target_compile_options(flavorcurses PRIVATE /W4)
else()
    target_compile_options(flavorcurses PRIVATE -Wall -Wextra)
endif()
