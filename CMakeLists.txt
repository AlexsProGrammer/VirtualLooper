cmake_minimum_required(VERSION 3.15)

PROJECT(JUCE_LOOP_STATION
LANGUAGES C CXX
VERSION 1.0.0
)

### Start RELEASE
# Set Release as default build type if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Static linking configuration
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static libraries")

# JUCE static linking options
set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "Don't build JUCE Extras")
set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "Don't build JUCE Examples")

# Windows-specific static runtime settings
if(MSVC)
    # Use static runtime libraries for Release builds
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
### End RELEASE

# for clang-tidy(this enables finding system header files)
if(CMAKE_EXPORT_COMPILE_COMMANDS)
    set(CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES ${CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES})
endif()

# Platform-specific includes
if(WIN32)
    include_directories("C:/Program Files/JACK2/include")
    include_directories("D:/asiosdk/common")
elseif(APPLE)
    include_directories("/usr/local/include")
    include_directories("/usr/local/include/asiosdk")
elseif(UNIX)
    include_directories("/usr/include/jack")
    include_directories("/usr/local/include/asiosdk")
endif()

# Enable JUCE. Do not use find_package to prevent mixing up with one globally installed.
add_subdirectory(lib/JUCE)

add_subdirectory(src)
