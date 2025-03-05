cmake_minimum_required(VERSION 3.15)

PROJECT(JUCE_LOOP_STATION
LANGUAGES CXX
VERSION 1.0.0
)

# for clang-tidy(this enables finding system header files)
if(CMAKE_EXPORT_COMPILE_COMMANDS)
    set(CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES ${CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES})
endif()

# Nessessary Inlcudes
include_directories("C:/Program Files/JACK2/include")
include_directories("D:/asiosdk/common")


# Enable JUCE. Do not use find_package to prevent mixing up with one globally installed.
add_subdirectory(lib/JUCE)

add_subdirectory(src)