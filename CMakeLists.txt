cmake_minimum_required(VERSION 3.16)

project(sortowniaOdpadow
    VERSION 0.1.0
    DESCRIPTION "Symulacja sortowni odpadow (Systemy Operacyjne)"
    LANGUAGES C
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

find_package(Threads REQUIRED)

# Wspolne ustawienia kompilacji i sciezka do naglowkow
add_library(project_options INTERFACE)
target_include_directories(project_options
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_compile_definitions(project_options
    INTERFACE
        _POSIX_C_SOURCE=200809L
        _XOPEN_SOURCE=700
)
target_compile_options(project_options
    INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
)
target_link_libraries(project_options
    INTERFACE
        Threads::Threads
)

# Moduly wspolne: wszystkie pliki src/common/*.c trafiaja do biblioteki common
file(GLOB COMMON_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/*.c"
)

if(COMMON_SOURCES)
    add_library(common STATIC ${COMMON_SOURCES})
    target_link_libraries(common PUBLIC project_options)
else()
    add_library(common INTERFACE)
    target_link_libraries(common INTERFACE project_options)
endif()

# Procesy: kazdy plik src/processes/*.c buduje osobny plik wykonywalny w build/bin/
file(GLOB PROCESS_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/processes/*.c"
)

foreach(proc_src IN LISTS PROCESS_SOURCES)
    get_filename_component(proc_name "${proc_src}" NAME_WE)
    add_executable("${proc_name}" "${proc_src}")
    target_link_libraries("${proc_name}" PRIVATE common)
endforeach()
